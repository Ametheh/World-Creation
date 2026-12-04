// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationWallActor.h"
#include "WorldCreationMeshBuilder.h"
#include "ProceduralMeshComponent.h"
#include "EngineUtils.h"
#include "Materials/Material.h"
#include "MaterialDomain.h"

AWorldCreationWallActor::AWorldCreationWallActor()
{
	PrimaryActorTick.bCanEverTick = false;

	WallProcMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("WallProcMesh"));
	RootComponent = WallProcMesh;
	WallProcMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	WallProcMesh->SetCollisionObjectType(ECC_WorldStatic);
	WallProcMesh->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Block);
	WallProcMesh->bUseComplexAsSimpleCollision = false;

	WallParams.Height = 300.0f;
	WallParams.Thickness = 20.0f;
}

void AWorldCreationWallActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RebuildMesh();
}

void AWorldCreationWallActor::PostLoad()
{
	Super::PostLoad();
	RebuildMesh();
}

void AWorldCreationWallActor::SetCreateCollision(bool bCreate)
{
	bCreatePhysicsCollision = bCreate;
	if (WallProcMesh)
	{
		WallProcMesh->SetCollisionEnabled(bCreate ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
}

FVector AWorldCreationWallActor::GetWallDirection() const
{
	FVector Dir = WallParams.EndPoint - WallParams.StartPoint;
	Dir.Z = 0.0f;
	const float Len = Dir.Size();
	return Len > 0.01f ? Dir / Len : FVector::ForwardVector;
}

float AWorldCreationWallActor::GetWallLength() const
{
	FVector Dir = WallParams.EndPoint - WallParams.StartPoint;
	Dir.Z = 0.0f;
	return Dir.Size();
}

void AWorldCreationWallActor::UpdateActorTransformFromParams()
{
	const float BaseZ = (WallParams.StartPoint.Z + WallParams.EndPoint.Z) * 0.5f;
	FVector Center = (WallParams.StartPoint + WallParams.EndPoint) * 0.5f;
	Center.Z = BaseZ + WallParams.Height * 0.5f;

	const FVector Direction = WallParams.EndPoint - WallParams.StartPoint;
	const float Length = Direction.Size2D();

	SetActorLocation(Center);
	if (Length > 0.1f)
	{
		SetActorRotation(FRotationMatrix::MakeFromX(Direction.GetSafeNormal2D()).Rotator());
	}
}

void AWorldCreationWallActor::SetWallParameters(const FWallParameters& InParams)
{
	WallParams = InParams;
	WallParams.Height = FMath::Max(WallParams.Height, 1.0f);
	WallParams.Thickness = FMath::Max(WallParams.Thickness, 1.0f);
	WallParams.StartMiterAngle = FMath::Clamp(WallParams.StartMiterAngle, -60.0f, 60.0f);
	WallParams.EndMiterAngle = FMath::Clamp(WallParams.EndMiterAngle, -60.0f, 60.0f);

	UpdateActorTransformFromParams();
	RebuildMesh();
}

void AWorldCreationWallActor::SyncParametersFromActorTransform()
{
	const float HalfLen = GetWallLength() * 0.5f;
	if (HalfLen < 0.05f)
	{
		return;
	}

	const FVector ActorLoc = GetActorLocation();
	FVector Forward = GetActorForwardVector();
	Forward.Z = 0.0f;
	if (!Forward.Normalize())
	{
		Forward = GetWallDirection();
	}

	const FVector BottomCenter(ActorLoc.X, ActorLoc.Y, ActorLoc.Z - WallParams.Height * 0.5f);
	const FVector NewStart = BottomCenter - Forward * HalfLen;
	const FVector NewEnd = BottomCenter + Forward * HalfLen;

	if (!NewStart.Equals(WallParams.StartPoint, 0.01f) || !NewEnd.Equals(WallParams.EndPoint, 0.01f))
	{
		WallParams.StartPoint = NewStart;
		WallParams.EndPoint = NewEnd;
		RebuildMesh();
	}
}

// ===== 开洞操作 =====

void AWorldCreationWallActor::AddOpening(const FWallOpening& Opening)
{
	Openings.Add(Opening);
	RebuildMesh();
}

void AWorldCreationWallActor::RemoveOpening(int32 Index)
{
	if (!Openings.IsValidIndex(Index))
	{
		return;
	}
	Openings.RemoveAt(Index);
	RebuildMesh();
}

void AWorldCreationWallActor::UpdateOpening(int32 Index, const FWallOpening& NewOpening)
{
	if (!Openings.IsValidIndex(Index))
	{
		return;
	}
	Openings[Index] = NewOpening;
	RebuildMesh();
}

void AWorldCreationWallActor::ClearOpenings()
{
	Openings.Empty();
	RebuildMesh();
}

// ===== RebuildMesh =====

void AWorldCreationWallActor::RebuildMesh()
{
	if (!WallProcMesh)
	{
		return;
	}

	const float Length = GetWallLength();
	if (Length < 0.1f)
	{
		WallProcMesh->ClearAllMeshSections();
		WallProcMesh->ClearCollisionConvexMeshes();
		return;
	}

	const float HalfLen = Length * 0.5f;
	const float HalfT = WallParams.Thickness * 0.5f;
	const float H = FMath::Max(WallParams.Height, 1.0f);
	const float H2 = H * 0.5f;

	const float StartMiterRad = FMath::DegreesToRadians(FMath::Clamp(WallParams.StartMiterAngle, -60.0f, 60.0f));
	const float EndMiterRad = FMath::DegreesToRadians(FMath::Clamp(WallParams.EndMiterAngle, -60.0f, 60.0f));
	const float StartMiterOffset = HalfT * FMath::Tan(StartMiterRad);
	const float EndMiterOffset = HalfT * FMath::Tan(EndMiterRad);

	FWorldCreationMeshBuilder Builder;
	const float UVScale = FWorldCreationMeshBuilder::DefaultUVScale;

	const FVector NormalFront(0, 1, 0);
	const FVector NormalBack(0, -1, 0);
	const FVector NormalTop(0, 0, 1);
	const FVector NormalBottom(0, 0, -1);

	const FVector LeftEdgeDir(2.0f * StartMiterOffset, 2.0f * HalfT, 0.0f);
	const FVector NormalLeft = FVector::CrossProduct(LeftEdgeDir, FVector::UpVector).GetSafeNormal();
	const FVector RightEdgeDir(2.0f * EndMiterOffset, 2.0f * HalfT, 0.0f);
	const FVector NormalRight = FVector::CrossProduct(FVector::UpVector, RightEdgeDir).GetSafeNormal();

	// 本地开洞坐标（裁剪到墙体范围内）
	struct FLocalOp
	{
		float L = 0.0f;
		float R = 0.0f;
		float B = 0.0f;
		float T = 0.0f;
		EWallOpeningShape Shape = EWallOpeningShape::Rectangle;
		int32 ArchSegments = 12;
		bool bGenerateFrame = false;
		float FrameThickness = 6.0f;
		float FrameDepthOffset = 2.5f;
	};
	TArray<FLocalOp> LocalOps;
	for (const FWallOpening& Op : Openings)
	{
		const float Cx = Op.Position - HalfLen;
		const float L = FMath::Clamp(Cx - Op.Width * 0.5f, -HalfLen, HalfLen);
		const float R = FMath::Clamp(Cx + Op.Width * 0.5f, -HalfLen, HalfLen);
		const float B = FMath::Clamp(Op.ZOffset - H2, -H2, H2);
		const float T = FMath::Clamp(Op.ZOffset + Op.Height - H2, -H2, H2);
		if (R - L > 0.1f && T - B > 0.1f)
		{
			FLocalOp LO;
			LO.L = L;
			LO.R = R;
			LO.B = B;
			LO.T = T;
			LO.Shape = Op.Shape;
			LO.ArchSegments = FMath::Clamp(Op.ArchSegments, 4, 32);
			LO.bGenerateFrame = Op.bGenerateFrame;
			LO.FrameThickness = FMath::Clamp(Op.FrameThickness, 1.0f, 30.0f);
			LO.FrameDepthOffset = FMath::Clamp(Op.FrameDepthOffset, 0.0f, 20.0f);
			LocalOps.Add(LO);
		}
	}

	// X断点
	TArray<float> XBr;
	XBr.Add(-HalfLen);
	XBr.Add(HalfLen);
	for (const FLocalOp& LO : LocalOps)
	{
		XBr.Add(LO.L);
		XBr.Add(LO.R);
	}
	XBr.Sort();

	auto OverlapsOp = [&](float X1, float X2) -> int32
	{
		for (int32 i = 0; i < LocalOps.Num(); i++)
		{
			if (X1 < LocalOps[i].R - 0.01f && X2 > LocalOps[i].L + 0.01f)
			{
				return i;
			}
		}
		return -1;
	};

	auto GetFrontX = [&](float X) -> float
	{
		if (X <= -HalfLen + 0.01f) return X + StartMiterOffset;
		if (X >= HalfLen - 0.01f) return X + EndMiterOffset;
		return X;
	};

	auto GetBackX = [&](float X) -> float
	{
		if (X <= -HalfLen + 0.01f) return X - StartMiterOffset;
		if (X >= HalfLen - 0.01f) return X - EndMiterOffset;
		return X;
	};

	TArray<TArray<FVector>> ConvexBoxes;
	auto AddConvexSubBox = [&](float X1F, float X2F, float X1B, float X2B, float ZBot, float ZTop)
	{
		if (ZTop - ZBot < 0.5f) return;
		if (FMath::Max(X2F - X1F, X2B - X1B) < 0.5f) return;
		TArray<FVector> Hull;
		Hull.Reserve(8);
		Hull.Add(FVector(X1B, -HalfT, ZBot));
		Hull.Add(FVector(X2B, -HalfT, ZBot));
		Hull.Add(FVector(X2F,  HalfT, ZBot));
		Hull.Add(FVector(X1F,  HalfT, ZBot));
		Hull.Add(FVector(X1B, -HalfT, ZTop));
		Hull.Add(FVector(X2B, -HalfT, ZTop));
		Hull.Add(FVector(X2F,  HalfT, ZTop));
		Hull.Add(FVector(X1F,  HalfT, ZTop));
		ConvexBoxes.Add(MoveTemp(Hull));
	};

	// 遍历 X 区间：生成前面、背面、顶面、底面与对应简单凸包碰撞
	for (int32 i = 0; i < XBr.Num() - 1; i++)
	{
		const float X1 = XBr[i];
		const float X2 = XBr[i + 1];
		if (FMath::IsNearlyEqual(X1, X2, 0.01f))
		{
			continue;
		}

		const float X1F = GetFrontX(X1);
		const float X2F = GetFrontX(X2);
		const float X1B = GetBackX(X1);
		const float X2B = GetBackX(X2);

		const float uL = (X1 + HalfLen) * UVScale;
		const float uR = (X2 + HalfLen) * UVScale;
		const int32 OpI = OverlapsOp(X1, X2);

		if (OpI >= 0)
		{
			const FLocalOp& LO = LocalOps[OpI];

			// 窗台下方墙段
			if (LO.B > -H2 + 0.1f)
			{
				const float vTop = (LO.B + H2) * UVScale;
				Builder.AddQuad(
					FVector(X1F, HalfT, -H2), FVector(X2F, HalfT, -H2),
					FVector(X2F, HalfT, LO.B), FVector(X1F, HalfT, LO.B),
					NormalFront, FVector2D(uL, 0), FVector2D(uR, 0), FVector2D(uR, vTop), FVector2D(uL, vTop));
				Builder.AddQuad(
					FVector(X1B, -HalfT, -H2), FVector(X2B, -HalfT, -H2),
					FVector(X2B, -HalfT, LO.B), FVector(X1B, -HalfT, LO.B),
					NormalBack, FVector2D(uL, 0), FVector2D(uR, 0), FVector2D(uR, vTop), FVector2D(uL, vTop));
				AddConvexSubBox(X1F, X2F, X1B, X2B, -H2, LO.B);
			}

			// 门楣上方墙段
			if (LO.T < H2 - 0.1f)
			{
				const float vBot = (LO.T + H2) * UVScale;
				const float vTop = H * UVScale;
				Builder.AddQuad(
					FVector(X1F, HalfT, LO.T), FVector(X2F, HalfT, LO.T),
					FVector(X2F, HalfT, H2), FVector(X1F, HalfT, H2),
					NormalFront, FVector2D(uL, vBot), FVector2D(uR, vBot), FVector2D(uR, vTop), FVector2D(uL, vTop));
				Builder.AddQuad(
					FVector(X1B, -HalfT, LO.T), FVector(X2B, -HalfT, LO.T),
					FVector(X2B, -HalfT, H2), FVector(X1B, -HalfT, H2),
					NormalBack, FVector2D(uL, vBot), FVector2D(uR, vBot), FVector2D(uR, vTop), FVector2D(uL, vTop));
				AddConvexSubBox(X1F, X2F, X1B, X2B, LO.T, H2);
			}

			// 顶面与底面（仅当洞未贯通顶/底时绘制）
			if (LO.T < H2 - 0.1f)
			{
				Builder.AddQuad(
					FVector(X1B, -HalfT, H2), FVector(X2B, -HalfT, H2),
					FVector(X2F, HalfT, H2), FVector(X1F, HalfT, H2),
					NormalTop, FVector2D(uL, 0), FVector2D(uR, 0), FVector2D(uR, WallParams.Thickness * UVScale), FVector2D(uL, WallParams.Thickness * UVScale));
			}
			if (LO.B > -H2 + 0.1f)
			{
				Builder.AddQuad(
					FVector(X1B, -HalfT, -H2), FVector(X2B, -HalfT, -H2),
					FVector(X2F, HalfT, -H2), FVector(X1F, HalfT, -H2),
					NormalBottom, FVector2D(uL, 0), FVector2D(uR, 0), FVector2D(uR, WallParams.Thickness * UVScale), FVector2D(uL, WallParams.Thickness * UVScale));
			}
		}
		else
		{
			const float vTop = H * UVScale;
			Builder.AddQuad(
				FVector(X1F, HalfT, -H2), FVector(X2F, HalfT, -H2),
				FVector(X2F, HalfT, H2), FVector(X1F, HalfT, H2),
				NormalFront, FVector2D(uL, 0), FVector2D(uR, 0), FVector2D(uR, vTop), FVector2D(uL, vTop));
			Builder.AddQuad(
				FVector(X1B, -HalfT, -H2), FVector(X2B, -HalfT, -H2),
				FVector(X2B, -HalfT, H2), FVector(X1B, -HalfT, H2),
				NormalBack, FVector2D(uL, 0), FVector2D(uR, 0), FVector2D(uR, vTop), FVector2D(uL, vTop));
			Builder.AddQuad(
				FVector(X1B, -HalfT, H2), FVector(X2B, -HalfT, H2),
				FVector(X2F, HalfT, H2), FVector(X1F, HalfT, H2),
				NormalTop, FVector2D(uL, 0), FVector2D(uR, 0), FVector2D(uR, WallParams.Thickness * UVScale), FVector2D(uL, WallParams.Thickness * UVScale));
			Builder.AddQuad(
				FVector(X1B, -HalfT, -H2), FVector(X2B, -HalfT, -H2),
				FVector(X2F, HalfT, -H2), FVector(X1F, HalfT, -H2),
				NormalBottom, FVector2D(uL, 0), FVector2D(uR, 0), FVector2D(uR, WallParams.Thickness * UVScale), FVector2D(uL, WallParams.Thickness * UVScale));
			AddConvexSubBox(X1F, X2F, X1B, X2B, -H2, H2);
		}
	}

	FWorldCreationMeshBuilder FrameBuilder;
	auto EmitFrameBox = [&FrameBuilder, UVScale](float X0, float X1, float Y0, float Y1, float Z0, float Z1)
	{
		if (X1 - X0 < 0.2f || Y1 - Y0 < 0.2f || Z1 - Z0 < 0.2f) return;
		const FVector B0(X0, Y0, Z0), B1(X1, Y0, Z0), B2(X1, Y1, Z0), B3(X0, Y1, Z0);
		const FVector T0(X0, Y0, Z1), T1(X1, Y0, Z1), T2(X1, Y1, Z1), T3(X0, Y1, Z1);
		FrameBuilder.AddQuadAutoUV(B0, B1, T1, T0, FVector( 0, -1,  0), UVScale);
		FrameBuilder.AddQuadAutoUV(B1, B2, T2, T1, FVector( 1,  0,  0), UVScale);
		FrameBuilder.AddQuadAutoUV(B2, B3, T3, T2, FVector( 0,  1,  0), UVScale);
		FrameBuilder.AddQuadAutoUV(B3, B0, T0, T3, FVector(-1,  0,  0), UVScale);
		FrameBuilder.AddQuadAutoUV(T0, T1, T2, T3, FVector( 0,  0,  1), UVScale);
		FrameBuilder.AddQuadAutoUV(B3, B2, B1, B0, FVector( 0,  0, -1), UVScale);
	};

	// 洞口内侧壁面、拱形券面与参数化门窗框
	for (const FLocalOp& LO : LocalOps)
	{
		const float OpW = LO.R - LO.L;
		const float OpH = LO.T - LO.B;
		const float Cx = (LO.L + LO.R) * 0.5f;
		const float HalfW = OpW * 0.5f;
		const float u0 = (LO.L + HalfLen) * UVScale;
		const float u1 = (LO.R + HalfLen) * UVScale;
		const float vThick = WallParams.Thickness * UVScale;

		float SpringZ = LO.T;
		TArray<FVector2D> ArchPts; // (X, Z) 沿拱顶从左起拱点到右起拱点

		if (LO.Shape == EWallOpeningShape::RoundArch && OpW > 2.0f && OpH > 2.0f)
		{
			const float ArchH = FMath::Min(HalfW, OpH * 0.55f);
			SpringZ = LO.T - ArchH;
			const int32 N = FMath::Clamp(LO.ArchSegments, 4, 32);
			ArchPts.Reserve(N + 1);
			for (int32 k = 0; k <= N; ++k)
			{
				const float Theta = PI * (1.0f - static_cast<float>(k) / static_cast<float>(N));
				const float Px = Cx + HalfW * FMath::Cos(Theta);
				const float Pz = SpringZ + ArchH * FMath::Sin(Theta);
				ArchPts.Add(FVector2D(Px, Pz));
			}
		}
		else if (LO.Shape == EWallOpeningShape::PointedArch && OpW > 2.0f && OpH > 2.0f)
		{
			const float ArchH = FMath::Min(HalfW * 1.25f, OpH * 0.65f);
			SpringZ = LO.T - ArchH;
			const int32 HalfN = FMath::Max(2, FMath::Clamp(LO.ArchSegments, 4, 32) / 2);
			ArchPts.Reserve(HalfN * 2 + 1);

			// 左半哥特尖拱弧：以右起拱点为圆心、洞宽为半径并归一化到 ArchH，起拱处切线垂直、顶点尖锐
			constexpr float InvApexSin = 1.0f / 0.8660254f; // 1 / (sqrt(3)/2)
			for (int32 k = 0; k <= HalfN; ++k)
			{
				const float U = static_cast<float>(k) / static_cast<float>(HalfN);
				const float Px = LO.L + HalfW * U;
				const float Ratio = FMath::Clamp((LO.R - Px) / OpW, 0.5f, 1.0f);
				const float RawZ = FMath::Sqrt(FMath::Max(0.0f, 1.0f - Ratio * Ratio));
				const float Pz = SpringZ + ArchH * FMath::Min(1.0f, RawZ * InvApexSin);
				ArchPts.Add(FVector2D(Px, Pz));
			}
			// 右半对称镜像
			for (int32 k = HalfN - 1; k >= 0; --k)
			{
				const FVector2D& Mirror = ArchPts[k];
				ArchPts.Add(FVector2D(2.0f * Cx - Mirror.X, Mirror.Y));
			}
		}

		// 若为拱形洞口：生成前后拱肩墙面（Spandrel）及拱腹内曲面（Intrados）
		if (ArchPts.Num() >= 2)
		{
			float ArcDist = 0.0f;
			for (int32 k = 0; k < ArchPts.Num() - 1; ++k)
			{
				const FVector2D& P0 = ArchPts[k];
				const FVector2D& P1 = ArchPts[k + 1];
				const float Ua = (P0.X + HalfLen) * UVScale;
				const float Ub = (P1.X + HalfLen) * UVScale;
				const float V0 = (P0.Y + H2) * UVScale;
				const float V1 = (P1.Y + H2) * UVScale;
				const float VTop = (LO.T + H2) * UVScale;

				// 前面与背面拱肩（拱曲线到矩形上边界 LO.T）
				Builder.AddQuad(
					FVector(P0.X, HalfT, P0.Y), FVector(P1.X, HalfT, P1.Y),
					FVector(P1.X, HalfT, LO.T), FVector(P0.X, HalfT, LO.T),
					NormalFront, FVector2D(Ua, V0), FVector2D(Ub, V1), FVector2D(Ub, VTop), FVector2D(Ua, VTop));
				Builder.AddQuad(
					FVector(P0.X, -HalfT, P0.Y), FVector(P1.X, -HalfT, P1.Y),
					FVector(P1.X, -HalfT, LO.T), FVector(P0.X, -HalfT, LO.T),
					NormalBack, FVector2D(Ua, V0), FVector2D(Ub, V1), FVector2D(Ub, VTop), FVector2D(Ua, VTop));

				// 拱腹内曲面（法线朝洞口内侧下方）
				const float SegLen = FVector2D::Distance(P0, P1);
				const FVector ArchInNormal = FVector(P1.Y - P0.Y, 0.0f, -(P1.X - P0.X)).GetSafeNormal();
				const float S0 = ArcDist * UVScale;
				const float S1 = (ArcDist + SegLen) * UVScale;
				ArcDist += SegLen;

				Builder.AddQuad(
					FVector(P0.X, -HalfT, P0.Y), FVector(P1.X, -HalfT, P1.Y),
					FVector(P1.X,  HalfT, P1.Y), FVector(P0.X,  HalfT, P0.Y),
					ArchInNormal, FVector2D(S0, 0), FVector2D(S1, 0), FVector2D(S1, vThick), FVector2D(S0, vThick));
			}
		}
		else if (LO.T < H2 - 0.1f)
		{
			// 矩形洞顶面（法线向下）
			Builder.AddQuad(
				FVector(LO.L, -HalfT, LO.T), FVector(LO.R, -HalfT, LO.T),
				FVector(LO.R, HalfT, LO.T), FVector(LO.L, HalfT, LO.T),
				NormalBottom, FVector2D(u0, 0), FVector2D(u1, 0), FVector2D(u1, vThick), FVector2D(u0, vThick));
		}

		// 洞底面/窗台（法线向上）
		if (LO.B > -H2 + 0.1f)
		{
			Builder.AddQuad(
				FVector(LO.L, -HalfT, LO.B), FVector(LO.R, -HalfT, LO.B),
				FVector(LO.R, HalfT, LO.B), FVector(LO.L, HalfT, LO.B),
				NormalTop, FVector2D(u0, 0), FVector2D(u1, 0), FVector2D(u1, vThick), FVector2D(u0, vThick));
		}

		// 洞左右竖直侧壁（高度到起拱点 SpringZ）
		const float JambHeight = FMath::Max(0.0f, SpringZ - LO.B);
		if (JambHeight > 0.1f)
		{
			const float vJamb = JambHeight * UVScale;
			if (LO.L > -HalfLen + 0.1f)
			{
				Builder.AddQuad(
					FVector(LO.L, -HalfT, LO.B), FVector(LO.L, -HalfT, SpringZ),
					FVector(LO.L, HalfT, SpringZ), FVector(LO.L, HalfT, LO.B),
					FVector(1, 0, 0), FVector2D(0, 0), FVector2D(0, vJamb), FVector2D(vThick, vJamb), FVector2D(vThick, 0));
			}
			if (LO.R < HalfLen - 0.1f)
			{
				Builder.AddQuad(
					FVector(LO.R, -HalfT, LO.B), FVector(LO.R, -HalfT, SpringZ),
					FVector(LO.R, HalfT, SpringZ), FVector(LO.R, HalfT, LO.B),
					FVector(-1, 0, 0), FVector2D(0, 0), FVector2D(0, vJamb), FVector2D(vThick, vJamb), FVector2D(vThick, 0));
			}
		}

		// === 参数化门框/窗框占位体（写入 Section 1） ===
		if (LO.bGenerateFrame)
		{
			const float FT = FMath::Clamp(LO.FrameThickness, 1.0f, FMath::Min(OpW * 0.35f, OpH * 0.35f));
			const float FY = HalfT + LO.FrameDepthOffset;

			// 左右竖框
			EmitFrameBox(LO.L, LO.L + FT, -FY, FY, LO.B, SpringZ);
			EmitFrameBox(LO.R - FT, LO.R, -FY, FY, LO.B, SpringZ);

			if (ArchPts.Num() >= 2)
			{
				// 沿拱形曲线生成内缩门框券套
				const int32 NumPts = ArchPts.Num();
				TArray<FVector2D> InnerPts;
				InnerPts.Reserve(NumPts);
				for (int32 k = 0; k < NumPts; ++k)
				{
					if (k == 0)
					{
						InnerPts.Add(FVector2D(LO.L + FT, SpringZ));
						continue;
					}
					if (k == NumPts - 1)
					{
						InnerPts.Add(FVector2D(LO.R - FT, SpringZ));
						continue;
					}

					const FVector2D& Prev = ArchPts[k - 1];
					const FVector2D& Curr = ArchPts[k];
					const FVector2D& Next = ArchPts[k + 1];
					const FVector2D N0 = FVector2D(Curr.Y - Prev.Y, -(Curr.X - Prev.X)).GetSafeNormal();
					const FVector2D N1 = FVector2D(Next.Y - Curr.Y, -(Next.X - Curr.X)).GetSafeNormal();
					FVector2D AvgN = (N0 + N1).GetSafeNormal();
					if (AvgN.IsNearlyZero()) AvgN = FVector2D(0.0f, -1.0f);

					// 斜接补偿防止尖拱顶点变薄
					const float CosHalf = FMath::Max(0.5f, FVector2D::DotProduct(AvgN, N0));
					const float OffsetLen = FMath::Min(FT / CosHalf, FT * 1.6f);
					FVector2D InPt = Curr + AvgN * OffsetLen;
					InPt.Y = FMath::Max(InPt.Y, LO.B + FT);
					InnerPts.Add(InPt);
				}

				for (int32 k = 0; k < NumPts - 1; ++k)
				{
					const FVector2D& O0 = ArchPts[k];
					const FVector2D& O1 = ArchPts[k + 1];
					const FVector2D& I0 = InnerPts[k];
					const FVector2D& I1 = InnerPts[k + 1];

					// 前后面券套环
					FrameBuilder.AddQuadAutoUV(
						FVector(I0.X, FY, I0.Y), FVector(I1.X, FY, I1.Y),
						FVector(O1.X, FY, O1.Y), FVector(O0.X, FY, O0.Y),
						NormalFront, UVScale);
					FrameBuilder.AddQuadAutoUV(
						FVector(I0.X, -FY, I0.Y), FVector(I1.X, -FY, I1.Y),
						FVector(O1.X, -FY, O1.Y), FVector(O0.X, -FY, O0.Y),
						NormalBack, UVScale);

					// 内侧缘与外侧缘
					const FVector InNorm = FVector(I1.Y - I0.Y, 0.0f, -(I1.X - I0.X)).GetSafeNormal();
					const FVector OutNorm = -FVector(O1.Y - O0.Y, 0.0f, -(O1.X - O0.X)).GetSafeNormal();
					FrameBuilder.AddQuadAutoUV(
						FVector(I0.X, -FY, I0.Y), FVector(I1.X, -FY, I1.Y),
						FVector(I1.X,  FY, I1.Y), FVector(I0.X,  FY, I0.Y),
						InNorm, UVScale);
					FrameBuilder.AddQuadAutoUV(
						FVector(O0.X, -FY, O0.Y), FVector(O1.X, -FY, O1.Y),
						FVector(O1.X,  FY, O1.Y), FVector(O0.X,  FY, O0.Y),
						OutNorm, UVScale);
				}
			}
			else
			{
				// 矩形顶框
				EmitFrameBox(LO.L, LO.R, -FY, FY, LO.T - FT, LO.T);
			}

			// 窗洞底部加厚窗台板（仅非落地洞口）
			if (LO.B > -H2 + 1.0f)
			{
				EmitFrameBox(LO.L - 2.0f, LO.R + 2.0f, -(FY + 1.5f), (FY + 1.5f), LO.B, LO.B + FT);
			}
		}
	}

	// 左右端面（斜切面）
	auto GetSideOpening = [&](float XEdge) -> TPair<bool, FLocalOp>
	{
		for (const FLocalOp& LO : LocalOps)
		{
			if ((XEdge < 0 && LO.L <= XEdge + 0.1f) || (XEdge > 0 && LO.R >= XEdge - 0.1f))
			{
				return TPair<bool, FLocalOp>(true, LO);
			}
		}
		return TPair<bool, FLocalOp>(false, FLocalOp());
	};

	auto EmitEndCap = [&](float XEdge, float MiterOffset, const FVector& Normal)
	{
		const float XFront = XEdge + MiterOffset;
		const float XBack = XEdge - MiterOffset;
		const float vThick = WallParams.Thickness * UVScale;
		const auto Side = GetSideOpening(XEdge);
		if (!Side.Key)
		{
			Builder.AddQuad(
				FVector(XBack, -HalfT, -H2), FVector(XBack, -HalfT, H2),
				FVector(XFront, HalfT, H2), FVector(XFront, HalfT, -H2),
				Normal, FVector2D(0, 0), FVector2D(0, H * UVScale), FVector2D(vThick, H * UVScale), FVector2D(vThick, 0));
		}
		else
		{
			const FLocalOp& LO = Side.Value;
			if (LO.B > -H2 + 0.1f)
			{
				const float vB = (LO.B + H2) * UVScale;
				Builder.AddQuad(
					FVector(XBack, -HalfT, -H2), FVector(XBack, -HalfT, LO.B),
					FVector(XFront, HalfT, LO.B), FVector(XFront, HalfT, -H2),
					Normal, FVector2D(0, 0), FVector2D(0, vB), FVector2D(vThick, vB), FVector2D(vThick, 0));
			}
			if (LO.T < H2 - 0.1f)
			{
				const float vT = (LO.T + H2) * UVScale;
				Builder.AddQuad(
					FVector(XBack, -HalfT, LO.T), FVector(XBack, -HalfT, H2),
					FVector(XFront, HalfT, H2), FVector(XFront, HalfT, LO.T),
					Normal, FVector2D(0, vT), FVector2D(0, H * UVScale), FVector2D(vThick, H * UVScale), FVector2D(vThick, vT));
			}
		}
	};

	EmitEndCap(-HalfLen, StartMiterOffset, NormalLeft);
	EmitEndCap(HalfLen, EndMiterOffset, NormalRight);

	Builder.ApplyToComponent(WallProcMesh, bCreatePhysicsCollision, 0, true);
	if (!FrameBuilder.IsEmpty())
	{
		FrameBuilder.ApplyToComponent(WallProcMesh, false, 1, false);
	}

	// 配置简洁凸包碰撞（支持物理模拟且门洞可自由通行）
	WallProcMesh->ClearCollisionConvexMeshes();
	if (bCreatePhysicsCollision)
	{
		WallProcMesh->bUseComplexAsSimpleCollision = false;
		for (const TArray<FVector>& Hull : ConvexBoxes)
		{
			WallProcMesh->AddCollisionConvexMesh(Hull);
		}
		WallProcMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		WallProcMesh->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Block);
	}
	else
	{
		WallProcMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	UMaterialInterface* MatToUse = WallParams.WallMaterial.Get();
	if (!MatToUse)
	{
		MatToUse = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
	}
	WallProcMesh->SetMaterial(0, MatToUse);

	if (!FrameBuilder.IsEmpty())
	{
		UMaterialInterface* FrameMatToUse = WallParams.FrameMaterial.Get() ? WallParams.FrameMaterial.Get() : MatToUse;
		WallProcMesh->SetMaterial(1, FrameMatToUse);
	}
}

#if WITH_EDITOR
void AWorldCreationWallActor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	UpdateActorTransformFromParams();
	RebuildMesh();
}

void AWorldCreationWallActor::PostEditMove(bool bFinished)
{
	Super::PostEditMove(bFinished);
	SyncParametersFromActorTransform();
	if (bFinished && GetWorld())
	{
		UpdateWallAndNeighbors(this, GetWorld());
	}
}

void AWorldCreationWallActor::PostEditUndo()
{
	Super::PostEditUndo();
	UpdateActorTransformFromParams();
	RebuildMesh();
	if (GetWorld())
	{
		UpdateWallAndNeighbors(this, GetWorld());
	}
}
#endif

// ===== 墙角斜切（按同层 Z 过滤） =====

static bool AreWallEndpointsConnected(const FVector& A, const FVector& B, float XYThreshold, float ZThreshold = 50.0f)
{
	return FVector::Dist2D(A, B) < XYThreshold && FMath::Abs(A.Z - B.Z) < ZThreshold;
}

void AWorldCreationWallActor::UpdateMiterAngles()
{
	if (!GetWorld() || !WallParams.bAutoMiter)
	{
		return;
	}

	UWorld* World = GetWorld();
	const float Threshold = WallParams.Thickness * 1.5f;
	const FVector MyStart = WallParams.StartPoint;
	const FVector MyEnd = WallParams.EndPoint;
	const FVector MyDir = (MyEnd - MyStart).GetSafeNormal2D();
	if (MyDir.IsNearlyZero())
	{
		return;
	}

	float StartMiter = 0.0f;
	float EndMiter = 0.0f;
	int32 StartConnCount = 0;
	int32 EndConnCount = 0;

	for (TActorIterator<AWorldCreationWallActor> It(World); It; ++It)
	{
		AWorldCreationWallActor* OtherWall = *It;
		if (!OtherWall || OtherWall == this || !IsValid(OtherWall) || OtherWall->HasAnyFlags(RF_Transient))
		{
			continue;
		}

		const FWallParameters& OtherParams = OtherWall->GetWallParameters();
		if (OtherParams.FloorLevel != WallParams.FloorLevel)
		{
			continue;
		}
		const FVector OtherStart = OtherParams.StartPoint;
		const FVector OtherEnd = OtherParams.EndPoint;

		// 检查起始端是否与另一面墙在同层相连
		const bool bStartToOtherStart = AreWallEndpointsConnected(MyStart, OtherStart, Threshold);
		const bool bStartToOtherEnd = AreWallEndpointsConnected(MyStart, OtherEnd, Threshold);
		if (bStartToOtherStart || bStartToOtherEnd)
		{
			++StartConnCount;
			const FVector OtherDirAtJoint = bStartToOtherStart
				? (OtherEnd - OtherStart).GetSafeNormal2D()
				: (OtherStart - OtherEnd).GetSafeNormal2D();

			if (!OtherDirAtJoint.IsNearlyZero())
			{
				const float Dot = FMath::Clamp(FVector::DotProduct(MyDir, OtherDirAtJoint), -1.0f, 1.0f);
				const float AngleDeg = FMath::RadiansToDegrees(FMath::Acos(Dot));
				StartMiter = -(180.0f - AngleDeg) * 0.5f;
				const FVector Cross = FVector::CrossProduct(MyDir, OtherDirAtJoint);
				if (Cross.Z > 0.0f)
				{
					StartMiter = -StartMiter;
				}
				StartMiter = FMath::Clamp(StartMiter, -60.0f, 60.0f);
			}
		}

		// 检查末端是否与另一面墙在同层相连
		const bool bEndToOtherStart = AreWallEndpointsConnected(MyEnd, OtherStart, Threshold);
		const bool bEndToOtherEnd = AreWallEndpointsConnected(MyEnd, OtherEnd, Threshold);
		if (bEndToOtherStart || bEndToOtherEnd)
		{
			++EndConnCount;
			const FVector OtherDirAtJoint = bEndToOtherStart
				? (OtherEnd - OtherStart).GetSafeNormal2D()
				: (OtherStart - OtherEnd).GetSafeNormal2D();

			if (!OtherDirAtJoint.IsNearlyZero())
			{
				const FVector MyDirAtEnd = -MyDir;
				const float Dot = FMath::Clamp(FVector::DotProduct(MyDirAtEnd, OtherDirAtJoint), -1.0f, 1.0f);
				const float AngleDeg = FMath::RadiansToDegrees(FMath::Acos(Dot));
				EndMiter = -(180.0f - AngleDeg) * 0.5f;
				const FVector Cross = FVector::CrossProduct(MyDirAtEnd, OtherDirAtJoint);
				if (Cross.Z > 0.0f)
				{
					EndMiter = -EndMiter;
				}
				EndMiter = FMath::Clamp(EndMiter, -60.0f, 60.0f);
			}
		}
	}

	// 仅标准两墙转角（L 型）使用斜切；T 字/十字路口（>=2 面邻墙汇交）使用 0° 平齐对接避免尖角穿模
	WallParams.StartMiterAngle = (StartConnCount == 1) ? StartMiter : 0.0f;
	WallParams.EndMiterAngle = (EndConnCount == 1) ? EndMiter : 0.0f;
}

void AWorldCreationWallActor::UpdateWallAndNeighbors(AWorldCreationWallActor* TargetWall, UWorld* World)
{
	if (!TargetWall || !World)
	{
		return;
	}

	const float Threshold = TargetWall->GetWallParameters().Thickness * 1.5f;
	const FVector TargetStart = TargetWall->WallParams.StartPoint;
	const FVector TargetEnd = TargetWall->WallParams.EndPoint;

	TargetWall->UpdateMiterAngles();
	TargetWall->RebuildMesh();

	for (TActorIterator<AWorldCreationWallActor> It(World); It; ++It)
	{
		AWorldCreationWallActor* OtherWall = *It;
		if (!OtherWall || OtherWall == TargetWall || !IsValid(OtherWall) || OtherWall->HasAnyFlags(RF_Transient))
		{
			continue;
		}

		const FWallParameters& OtherParams = OtherWall->GetWallParameters();
		if (OtherParams.FloorLevel != TargetWall->WallParams.FloorLevel)
		{
			continue;
		}
		const FVector OtherStart = OtherParams.StartPoint;
		const FVector OtherEnd = OtherParams.EndPoint;

		if (AreWallEndpointsConnected(TargetStart, OtherStart, Threshold) ||
			AreWallEndpointsConnected(TargetStart, OtherEnd, Threshold) ||
			AreWallEndpointsConnected(TargetEnd, OtherStart, Threshold) ||
			AreWallEndpointsConnected(TargetEnd, OtherEnd, Threshold))
		{
#if WITH_EDITOR
			OtherWall->Modify();
#endif
			OtherWall->UpdateMiterAngles();
			OtherWall->RebuildMesh();
		}
	}
}

void AWorldCreationWallActor::UpdateNeighborsForRemovedWall(const FWallParameters& RemovedParams, UWorld* World, const AWorldCreationWallActor* IgnoreWall)
{
	if (!World)
	{
		return;
	}

	const float Threshold = RemovedParams.Thickness * 1.5f;
	for (TActorIterator<AWorldCreationWallActor> It(World); It; ++It)
	{
		AWorldCreationWallActor* OtherWall = *It;
		if (!OtherWall || OtherWall == IgnoreWall || !IsValid(OtherWall) || OtherWall->HasAnyFlags(RF_Transient))
		{
			continue;
		}

		const FWallParameters& OtherParams = OtherWall->GetWallParameters();
		if (OtherParams.FloorLevel != RemovedParams.FloorLevel)
		{
			continue;
		}
		const FVector OtherStart = OtherParams.StartPoint;
		const FVector OtherEnd = OtherParams.EndPoint;

		if (AreWallEndpointsConnected(RemovedParams.StartPoint, OtherStart, Threshold) ||
			AreWallEndpointsConnected(RemovedParams.StartPoint, OtherEnd, Threshold) ||
			AreWallEndpointsConnected(RemovedParams.EndPoint, OtherStart, Threshold) ||
			AreWallEndpointsConnected(RemovedParams.EndPoint, OtherEnd, Threshold))
		{
			OtherWall->Modify();
			OtherWall->UpdateMiterAngles();
			OtherWall->RebuildMesh();
		}
	}
}
