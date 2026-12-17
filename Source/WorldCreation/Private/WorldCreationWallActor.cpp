// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationWallActor.h"
#include "WorldCreationMeshBuilder.h"
#include "ProceduralMeshComponent.h"
#include "EngineUtils.h"
#include "Materials/Material.h"
#include "MaterialDomain.h"

namespace WallBuilderHelper
{
	static void EmitOrientedBox(
		FWorldCreationMeshBuilder& Builder,
		const FVector& B0, const FVector& B1, const FVector& B2, const FVector& B3,
		float Z0, float Z1,
		float UVScale)
	{
		if (Z1 - Z0 < 0.2f) return;
		const FVector P0(B0.X, B0.Y, Z0), P1(B1.X, B1.Y, Z0), P2(B2.X, B2.Y, Z0), P3(B3.X, B3.Y, Z0);
		const FVector T0(B0.X, B0.Y, Z1), T1(B1.X, B1.Y, Z1), T2(B2.X, B2.Y, Z1), T3(B3.X, B3.Y, Z1);

		const FVector Center = (B0 + B1 + B2 + B3) * 0.25f;
		auto OutwardNormal = [&Center](const FVector& A, const FVector& B) -> FVector
		{
			const FVector Edge = (B - A).GetSafeNormal2D();
			FVector N(-Edge.Y, Edge.X, 0.0f);
			const FVector Mid = (A + B) * 0.5f;
			if (FVector::DotProduct(N, Mid - Center) < 0.0f)
			{
				N = -N;
			}
			return N.GetSafeNormal();
		};

		Builder.AddQuadAutoUV(P0, P1, T1, T0, OutwardNormal(B0, B1), UVScale);
		Builder.AddQuadAutoUV(P1, P2, T2, T1, OutwardNormal(B1, B2), UVScale);
		Builder.AddQuadAutoUV(P2, P3, T3, T2, OutwardNormal(B2, B3), UVScale);
		Builder.AddQuadAutoUV(P3, P0, T0, T3, OutwardNormal(B3, B0), UVScale);
		Builder.AddQuadAutoUV(T0, T1, T2, T3, FVector::UpVector, UVScale);
		Builder.AddQuadAutoUV(P3, P2, P1, P0, FVector::DownVector, UVScale);
	}

	static void AddOrientedConvexHull(
		TArray<TArray<FVector>>& OutHulls,
		const FVector& B0, const FVector& B1, const FVector& B2, const FVector& B3,
		float Z0, float Z1)
	{
		if (Z1 - Z0 < 0.5f) return;
		TArray<FVector> Hull;
		Hull.Reserve(8);
		Hull.Add(FVector(B0.X, B0.Y, Z0));
		Hull.Add(FVector(B1.X, B1.Y, Z0));
		Hull.Add(FVector(B2.X, B2.Y, Z0));
		Hull.Add(FVector(B3.X, B3.Y, Z0));
		Hull.Add(FVector(B0.X, B0.Y, Z1));
		Hull.Add(FVector(B1.X, B1.Y, Z1));
		Hull.Add(FVector(B2.X, B2.Y, Z1));
		Hull.Add(FVector(B3.X, B3.Y, Z1));
		OutHulls.Add(MoveTemp(Hull));
	}
}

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

float AWorldCreationWallActor::GetWallArcLength() const
{
	const float ChordLen = GetWallLength();
	if (!IsCurvedWall() || ChordLen < 0.1f)
	{
		return ChordLen;
	}

	const float L = ChordLen * 0.5f;
	const float S = FMath::Clamp(WallParams.CurveArcOffset, -L * 1.8f, L * 1.8f);
	const float AbsS = FMath::Abs(S);
	if (AbsS < 0.5f)
	{
		return ChordLen;
	}

	const float R = (L * L + AbsS * AbsS) / (2.0f * AbsS);
	const float HalfSweep = 2.0f * FMath::Atan2(AbsS, L);
	return 2.0f * R * HalfSweep;
}

FVector AWorldCreationWallActor::EvaluateLocalCenterline(float ArcDist, FVector* OutTangent, FVector* OutNormal) const
{
	const float ChordLen = GetWallLength();
	const float L = ChordLen * 0.5f;
	if (!IsCurvedWall() || ChordLen < 0.1f)
	{
		if (OutTangent) *OutTangent = FVector::ForwardVector;
		if (OutNormal) *OutNormal = FVector::RightVector;
		return FVector(FMath::Clamp(ArcDist, 0.0f, ChordLen) - L, 0.0f, 0.0f);
	}

	const float S = FMath::Clamp(WallParams.CurveArcOffset, -L * 1.8f, L * 1.8f);
	const float AbsS = FMath::Abs(S);
	const float Cy = (S * S - L * L) / (2.0f * S);
	const float R = (L * L + AbsS * AbsS) / (2.0f * AbsS);
	const float HalfSweep = 2.0f * FMath::Atan2(AbsS, L);
	const float TotalArc = FMath::Max(2.0f * R * HalfSweep, 0.01f);
	const float U = FMath::Clamp(ArcDist / TotalArc, 0.0f, 1.0f);

	FVector Pos;
	FVector Tan;
	if (S > 0.0f)
	{
		const float Theta = (PI * 0.5f) + HalfSweep * (1.0f - 2.0f * U);
		Pos = FVector(R * FMath::Cos(Theta), Cy + R * FMath::Sin(Theta), 0.0f);
		Tan = FVector(FMath::Sin(Theta), -FMath::Cos(Theta), 0.0f).GetSafeNormal();
	}
	else
	{
		const float Theta = (-PI * 0.5f) - HalfSweep * (1.0f - 2.0f * U);
		Pos = FVector(R * FMath::Cos(Theta), Cy + R * FMath::Sin(Theta), 0.0f);
		Tan = FVector(-FMath::Sin(Theta), FMath::Cos(Theta), 0.0f).GetSafeNormal();
	}

	// +Y 侧外法线（与直线墙 NormalFront(0,1,0) 保持一致）
	const FVector Norm(-Tan.Y, Tan.X, 0.0f);
	if (OutTangent) *OutTangent = Tan;
	if (OutNormal) *OutNormal = Norm.GetSafeNormal();
	return Pos;
}

void AWorldCreationWallActor::SampleCenterlinePoints(TArray<FVector>& OutWorldPoints) const
{
	OutWorldPoints.Reset();
	if (!IsCurvedWall() || GetWallLength() < 0.1f)
	{
		OutWorldPoints.Add(WallParams.StartPoint);
		OutWorldPoints.Add(WallParams.EndPoint);
		return;
	}

	const int32 Segs = FMath::Clamp(WallParams.ArcSegments, 4, 64);
	const float TotalArc = GetWallArcLength();
	const float BaseZ = (WallParams.StartPoint.Z + WallParams.EndPoint.Z) * 0.5f;
	const FVector MidXY = (WallParams.StartPoint + WallParams.EndPoint) * 0.5f;
	const FVector Forward = GetWallDirection();
	const FTransform BaseTransform(FRotationMatrix::MakeFromX(Forward).Rotator(), FVector(MidXY.X, MidXY.Y, BaseZ));

	OutWorldPoints.Reserve(Segs + 1);
	for (int32 i = 0; i <= Segs; ++i)
	{
		const float Dist = TotalArc * (static_cast<float>(i) / static_cast<float>(Segs));
		const FVector LocalPt = EvaluateLocalCenterline(Dist);
		FVector WorldPt = BaseTransform.TransformPosition(LocalPt);
		WorldPt.Z = FMath::Lerp(WallParams.StartPoint.Z, WallParams.EndPoint.Z, static_cast<float>(i) / static_cast<float>(Segs));
		OutWorldPoints.Add(WorldPt);
	}
}

float AWorldCreationWallActor::GetTopHeightAtRatio(float Ratio) const
{
	const float T = FMath::Clamp(Ratio, 0.0f, 1.0f);
	const float StartH = FMath::Max(WallParams.Height, 1.0f);
	if (WallParams.TopProfile == EWallTopProfile::Flat)
	{
		return StartH;
	}

	const float EndH = FMath::Max(WallParams.EndHeight, 1.0f);
	if (WallParams.TopProfile == EWallTopProfile::Sloped)
	{
		return FMath::Lerp(StartH, EndH, T);
	}

	// GablePeak
	const float PeakRatio = FMath::Clamp(WallParams.PeakOffsetRatio, 0.05f, 0.95f);
	const float PeakH = FMath::Max(WallParams.PeakHeight, 1.0f);
	if (T <= PeakRatio)
	{
		return FMath::Lerp(StartH, PeakH, T / PeakRatio);
	}
	return FMath::Lerp(PeakH, EndH, (T - PeakRatio) / (1.0f - PeakRatio));
}

void AWorldCreationWallActor::FlipWallFacing()
{
	const float TotalArc = GetWallArcLength();
	Swap(WallParams.StartPoint, WallParams.EndPoint);
	WallParams.CurveArcOffset = -WallParams.CurveArcOffset;
	Swap(WallParams.StartMiterAngle, WallParams.EndMiterAngle);
	if (WallParams.TopProfile != EWallTopProfile::Flat)
	{
		Swap(WallParams.Height, WallParams.EndHeight);
		WallParams.PeakOffsetRatio = FMath::Clamp(1.0f - WallParams.PeakOffsetRatio, 0.05f, 0.95f);
	}

	for (FWallOpening& Op : Openings)
	{
		Op.Position = FMath::Clamp(TotalArc - Op.Position, 0.0f, TotalArc);
	}

	UpdateActorTransformFromParams();
	if (GetWorld())
	{
		UpdateWallAndNeighbors(this, GetWorld());
	}
	else
	{
		RebuildMesh();
	}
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
	WallParams.EndHeight = FMath::Max(WallParams.EndHeight, 1.0f);
	WallParams.PeakHeight = FMath::Max(WallParams.PeakHeight, 1.0f);
	WallParams.PeakOffsetRatio = FMath::Clamp(WallParams.PeakOffsetRatio, 0.05f, 0.95f);
	WallParams.Thickness = FMath::Max(WallParams.Thickness, 1.0f);
	WallParams.StartMiterAngle = FMath::Clamp(WallParams.StartMiterAngle, -60.0f, 60.0f);
	WallParams.EndMiterAngle = FMath::Clamp(WallParams.EndMiterAngle, -60.0f, 60.0f);
	WallParams.ArcSegments = FMath::Clamp(WallParams.ArcSegments, 4, 64);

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
	if (!WallProcMesh || FWorldCreationMeshBuilder::IsRebuildSuppressed())
	{
		return;
	}

	if (GetWallLength() < 0.1f)
	{
		WallProcMesh->ClearAllMeshSections();
		WallProcMesh->ClearCollisionConvexMeshes();
		return;
	}

	if (IsCurvedWall())
	{
		RebuildCurvedMesh();
	}
	else
	{
		RebuildStraightMesh();
	}
}

void AWorldCreationWallActor::FinalizeMeshSections(
	FWorldCreationMeshBuilder& OuterBuilder,
	FWorldCreationMeshBuilder& InnerBuilder,
	FWorldCreationMeshBuilder& EdgeBuilder,
	FWorldCreationMeshBuilder& FrameBuilder,
	FWorldCreationMeshBuilder& FillBuilder,
	const TArray<TArray<FVector>>& ConvexBoxes)
{
	const int32 OldSectionCount = WallProcMesh->GetNumSections();
	const int32 NewSectionCount = (!OuterBuilder.IsEmpty() ? 1 : 0) + (!InnerBuilder.IsEmpty() ? 1 : 0)
		+ (!EdgeBuilder.IsEmpty() ? 1 : 0) + (!FrameBuilder.IsEmpty() ? 1 : 0) + (!FillBuilder.IsEmpty() ? 1 : 0);
	if (NewSectionCount == 0 || OldSectionCount > NewSectionCount)
	{
		// Dropping sections needs a full clear so PMC's section array shrinks; otherwise overwrite in place.
		WallProcMesh->ClearAllMeshSections();
	}

	UMaterialInterface* DefaultMat = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
	UMaterialInterface* BaseWallMat = WallParams.WallMaterial.Get() ? WallParams.WallMaterial.Get() : DefaultMat;
	UMaterialInterface* OuterMat = WallParams.OuterMaterial.Get() ? WallParams.OuterMaterial.Get() : BaseWallMat;
	UMaterialInterface* InnerMat = WallParams.InnerMaterial.Get() ? WallParams.InnerMaterial.Get() : BaseWallMat;
	UMaterialInterface* FrameMat = WallParams.FrameMaterial.Get() ? WallParams.FrameMaterial.Get() : BaseWallMat;
	UMaterialInterface* LeafMat = WallParams.LeafMaterial.Get() ? WallParams.LeafMaterial.Get() : FrameMat;

	int32 NextSection = 0;
	auto UploadSection = [&](const FWorldCreationMeshBuilder& Builder, UMaterialInterface* Mat)
	{
		if (Builder.IsEmpty()) return;
		// Sections are uploaded without collision; convex hulls are applied once below.
		Builder.ApplyToComponent(WallProcMesh, false, NextSection, false);
		WallProcMesh->SetMaterial(NextSection, Mat);
		++NextSection;
	};

	UploadSection(OuterBuilder, OuterMat);
	UploadSection(InnerBuilder, InnerMat);
	UploadSection(EdgeBuilder, BaseWallMat);
	UploadSection(FrameBuilder, FrameMat);
	UploadSection(FillBuilder, LeafMat);

	if (NewSectionCount > 0 && NextSection == 0)
	{
		WallProcMesh->ClearAllMeshSections();
	}

	// 批量配置简单凸包碰撞（单次物理重建，门洞可自由通行）
	FWorldCreationMeshBuilder::ApplyConvexCollision(WallProcMesh, ConvexBoxes, bCreatePhysicsCollision);
}

void AWorldCreationWallActor::RebuildStraightMesh()
{
	const float Length = GetWallLength();
	const float HalfLen = Length * 0.5f;
	const float HalfT = WallParams.Thickness * 0.5f;
	const float H = FMath::Max(WallParams.Height, 1.0f);
	const float H2 = H * 0.5f;

	const float StartMiterRad = FMath::DegreesToRadians(FMath::Clamp(WallParams.StartMiterAngle, -60.0f, 60.0f));
	const float EndMiterRad = FMath::DegreesToRadians(FMath::Clamp(WallParams.EndMiterAngle, -60.0f, 60.0f));
	const float StartMiterOffset = HalfT * FMath::Tan(StartMiterRad);
	const float EndMiterOffset = HalfT * FMath::Tan(EndMiterRad);

	FWorldCreationMeshBuilder OuterBuilder;
	FWorldCreationMeshBuilder InnerBuilder;
	FWorldCreationMeshBuilder EdgeBuilder;
	FWorldCreationMeshBuilder FrameBuilder;
	FWorldCreationMeshBuilder FillBuilder;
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
	auto EvalTopLocalZ = [&](float LocalX) -> float
	{
		const float Ratio = (Length > 0.01f) ? FMath::Clamp((LocalX + HalfLen) / Length, 0.0f, 1.0f) : 0.0f;
		return -H2 + GetTopHeightAtRatio(Ratio);
	};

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
		EWallOpeningFillType FillType = EWallOpeningFillType::None;
		float DoorOpenAngle = 45.0f;
		bool bFlipDoorSwing = false;
		bool bFillHasCollision = false;
	};
	TArray<FLocalOp> LocalOps;
	for (const FWallOpening& Op : Openings)
	{
		const float Cx = Op.Position - HalfLen;
		const float L = FMath::Clamp(Cx - Op.Width * 0.5f, -HalfLen, HalfLen);
		const float R = FMath::Clamp(Cx + Op.Width * 0.5f, -HalfLen, HalfLen);
		const float MaxLocalTop = FMath::Min(EvalTopLocalZ(L), EvalTopLocalZ(R));
		const float B = FMath::Clamp(Op.ZOffset - H2, -H2, MaxLocalTop);
		const float T = FMath::Clamp(Op.ZOffset + Op.Height - H2, -H2, MaxLocalTop);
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
			LO.FillType = Op.FillType;
			LO.DoorOpenAngle = FMath::Clamp(Op.DoorOpenAngle, 0.0f, 135.0f);
			LO.bFlipDoorSwing = Op.bFlipDoorSwing;
			LO.bFillHasCollision = Op.bFillHasCollision;
			LocalOps.Add(LO);
		}
	}

	// X断点（山墙模式自动注入脊点 X）
	TArray<float> XBr;
	XBr.Add(-HalfLen);
	XBr.Add(HalfLen);
	if (WallParams.TopProfile == EWallTopProfile::GablePeak)
	{
		const float PeakX = -HalfLen + FMath::Clamp(WallParams.PeakOffsetRatio, 0.05f, 0.95f) * Length;
		XBr.Add(PeakX);
	}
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
	auto AddConvexSlopedBox = [&](float X1F, float X2F, float X1B, float X2B, float ZBot, float ZTop1, float ZTop2)
	{
		if (FMath::Max(ZTop1, ZTop2) - ZBot < 0.5f) return;
		if (FMath::Max(X2F - X1F, X2B - X1B) < 0.5f) return;
		TArray<FVector> Hull;
		Hull.Reserve(8);
		Hull.Add(FVector(X1B, -HalfT, ZBot));
		Hull.Add(FVector(X2B, -HalfT, ZBot));
		Hull.Add(FVector(X2F,  HalfT, ZBot));
		Hull.Add(FVector(X1F,  HalfT, ZBot));
		Hull.Add(FVector(X1B, -HalfT, ZTop1));
		Hull.Add(FVector(X2B, -HalfT, ZTop2));
		Hull.Add(FVector(X2F,  HalfT, ZTop2));
		Hull.Add(FVector(X1F,  HalfT, ZTop1));
		ConvexBoxes.Add(MoveTemp(Hull));
	};
	auto AddConvexSubBox = [&](float X1F, float X2F, float X1B, float X2B, float ZBot, float ZTop)
	{
		AddConvexSlopedBox(X1F, X2F, X1B, X2B, ZBot, ZTop, ZTop);
	};

	auto ComputeTopNormal = [](float X1, float Z1, float X2, float Z2) -> FVector
	{
		const FVector SlopeDir(X2 - X1, 0.0f, Z2 - Z1);
		FVector N = FVector::CrossProduct(FVector(0.0f, 1.0f, 0.0f), SlopeDir).GetSafeNormal();
		if (N.Z < 0.0f) N = -N;
		return N.IsNearlyZero() ? FVector::UpVector : N;
	};

	// 遍历 X 区间：外墙面 (+Y)、内墙面 (-Y)、顶面/底面与简单凸包碰撞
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

		const float ZTop1 = EvalTopLocalZ(X1);
		const float ZTop2 = EvalTopLocalZ(X2);
		const float vTop1 = (ZTop1 + H2) * UVScale;
		const float vTop2 = (ZTop2 + H2) * UVScale;
		const FVector SegTopNormal = ComputeTopNormal(X1, ZTop1, X2, ZTop2);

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
				OuterBuilder.AddQuad(
					FVector(X1F, HalfT, -H2), FVector(X2F, HalfT, -H2),
					FVector(X2F, HalfT, LO.B), FVector(X1F, HalfT, LO.B),
					NormalFront, FVector2D(uL, 0), FVector2D(uR, 0), FVector2D(uR, vTop), FVector2D(uL, vTop));
				InnerBuilder.AddQuad(
					FVector(X1B, -HalfT, -H2), FVector(X2B, -HalfT, -H2),
					FVector(X2B, -HalfT, LO.B), FVector(X1B, -HalfT, LO.B),
					NormalBack, FVector2D(uL, 0), FVector2D(uR, 0), FVector2D(uR, vTop), FVector2D(uL, vTop));
				AddConvexSubBox(X1F, X2F, X1B, X2B, -H2, LO.B);
			}

			// 门楣上方墙段（贴合斜顶/山墙）
			if (LO.T < FMath::Max(ZTop1, ZTop2) - 0.1f)
			{
				const float Top1 = FMath::Max(LO.T, ZTop1);
				const float Top2 = FMath::Max(LO.T, ZTop2);
				const float vBot = (LO.T + H2) * UVScale;
				OuterBuilder.AddQuad(
					FVector(X1F, HalfT, LO.T), FVector(X2F, HalfT, LO.T),
					FVector(X2F, HalfT, Top2), FVector(X1F, HalfT, Top1),
					NormalFront, FVector2D(uL, vBot), FVector2D(uR, vBot), FVector2D(uR, (Top2 + H2) * UVScale), FVector2D(uL, (Top1 + H2) * UVScale));
				InnerBuilder.AddQuad(
					FVector(X1B, -HalfT, LO.T), FVector(X2B, -HalfT, LO.T),
					FVector(X2B, -HalfT, Top2), FVector(X1B, -HalfT, Top1),
					NormalBack, FVector2D(uL, vBot), FVector2D(uR, vBot), FVector2D(uR, (Top2 + H2) * UVScale), FVector2D(uL, (Top1 + H2) * UVScale));
				AddConvexSlopedBox(X1F, X2F, X1B, X2B, LO.T, Top1, Top2);

				EdgeBuilder.AddQuad(
					FVector(X1B, -HalfT, Top1), FVector(X2B, -HalfT, Top2),
					FVector(X2F, HalfT, Top2), FVector(X1F, HalfT, Top1),
					SegTopNormal, FVector2D(uL, 0), FVector2D(uR, 0), FVector2D(uR, WallParams.Thickness * UVScale), FVector2D(uL, WallParams.Thickness * UVScale));
			}

			if (LO.B > -H2 + 0.1f)
			{
				EdgeBuilder.AddQuad(
					FVector(X1B, -HalfT, -H2), FVector(X2B, -HalfT, -H2),
					FVector(X2F, HalfT, -H2), FVector(X1F, HalfT, -H2),
					NormalBottom, FVector2D(uL, 0), FVector2D(uR, 0), FVector2D(uR, WallParams.Thickness * UVScale), FVector2D(uL, WallParams.Thickness * UVScale));
			}
		}
		else
		{
			OuterBuilder.AddQuad(
				FVector(X1F, HalfT, -H2), FVector(X2F, HalfT, -H2),
				FVector(X2F, HalfT, ZTop2), FVector(X1F, HalfT, ZTop1),
				NormalFront, FVector2D(uL, 0), FVector2D(uR, 0), FVector2D(uR, vTop2), FVector2D(uL, vTop1));
			InnerBuilder.AddQuad(
				FVector(X1B, -HalfT, -H2), FVector(X2B, -HalfT, -H2),
				FVector(X2B, -HalfT, ZTop2), FVector(X1B, -HalfT, ZTop1),
				NormalBack, FVector2D(uL, 0), FVector2D(uR, 0), FVector2D(uR, vTop2), FVector2D(uL, vTop1));
			EdgeBuilder.AddQuad(
				FVector(X1B, -HalfT, ZTop1), FVector(X2B, -HalfT, ZTop2),
				FVector(X2F, HalfT, ZTop2), FVector(X1F, HalfT, ZTop1),
				SegTopNormal, FVector2D(uL, 0), FVector2D(uR, 0), FVector2D(uR, WallParams.Thickness * UVScale), FVector2D(uL, WallParams.Thickness * UVScale));
			EdgeBuilder.AddQuad(
				FVector(X1B, -HalfT, -H2), FVector(X2B, -HalfT, -H2),
				FVector(X2F, HalfT, -H2), FVector(X1F, HalfT, -H2),
				NormalBottom, FVector2D(uL, 0), FVector2D(uR, 0), FVector2D(uR, WallParams.Thickness * UVScale), FVector2D(uL, WallParams.Thickness * UVScale));
			AddConvexSlopedBox(X1F, X2F, X1B, X2B, -H2, ZTop1, ZTop2);
		}
	}

	auto EmitAxisBox = [UVScale](FWorldCreationMeshBuilder& TargetBuilder, float X0, float X1, float Y0, float Y1, float Z0, float Z1)
	{
		if (X1 - X0 < 0.2f || Y1 - Y0 < 0.2f || Z1 - Z0 < 0.2f) return;
		const FVector B0(X0, Y0, Z0), B1(X1, Y0, Z0), B2(X1, Y1, Z0), B3(X0, Y1, Z0);
		const FVector T0(X0, Y0, Z1), T1(X1, Y0, Z1), T2(X1, Y1, Z1), T3(X0, Y1, Z1);
		TargetBuilder.AddQuadAutoUV(B0, B1, T1, T0, FVector( 0, -1,  0), UVScale);
		TargetBuilder.AddQuadAutoUV(B1, B2, T2, T1, FVector( 1,  0,  0), UVScale);
		TargetBuilder.AddQuadAutoUV(B2, B3, T3, T2, FVector( 0,  1,  0), UVScale);
		TargetBuilder.AddQuadAutoUV(B3, B0, T0, T3, FVector(-1,  0,  0), UVScale);
		TargetBuilder.AddQuadAutoUV(T0, T1, T2, T3, FVector( 0,  0,  1), UVScale);
		TargetBuilder.AddQuadAutoUV(B3, B2, B1, B0, FVector( 0,  0, -1), UVScale);
	};

	// 洞口内侧壁面、拱形券面、参数化门窗框与门扇/玻璃占位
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
		TArray<FVector2D> ArchPts;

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

			constexpr float InvApexSin = 1.0f / 0.8660254f;
			for (int32 k = 0; k <= HalfN; ++k)
			{
				const float U = static_cast<float>(k) / static_cast<float>(HalfN);
				const float Px = LO.L + HalfW * U;
				const float Ratio = FMath::Clamp((LO.R - Px) / OpW, 0.5f, 1.0f);
				const float RawZ = FMath::Sqrt(FMath::Max(0.0f, 1.0f - Ratio * Ratio));
				const float Pz = SpringZ + ArchH * FMath::Min(1.0f, RawZ * InvApexSin);
				ArchPts.Add(FVector2D(Px, Pz));
			}
			for (int32 k = HalfN - 1; k >= 0; --k)
			{
				const FVector2D& Mirror = ArchPts[k];
				ArchPts.Add(FVector2D(2.0f * Cx - Mirror.X, Mirror.Y));
			}
		}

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

				OuterBuilder.AddQuad(
					FVector(P0.X, HalfT, P0.Y), FVector(P1.X, HalfT, P1.Y),
					FVector(P1.X, HalfT, LO.T), FVector(P0.X, HalfT, LO.T),
					NormalFront, FVector2D(Ua, V0), FVector2D(Ub, V1), FVector2D(Ub, VTop), FVector2D(Ua, VTop));
				InnerBuilder.AddQuad(
					FVector(P0.X, -HalfT, P0.Y), FVector(P1.X, -HalfT, P1.Y),
					FVector(P1.X, -HalfT, LO.T), FVector(P0.X, -HalfT, LO.T),
					NormalBack, FVector2D(Ua, V0), FVector2D(Ub, V1), FVector2D(Ub, VTop), FVector2D(Ua, VTop));

				const float SegLen = FVector2D::Distance(P0, P1);
				const FVector ArchInNormal = FVector(P1.Y - P0.Y, 0.0f, -(P1.X - P0.X)).GetSafeNormal();
				const float S0 = ArcDist * UVScale;
				const float S1 = (ArcDist + SegLen) * UVScale;
				ArcDist += SegLen;

				EdgeBuilder.AddQuad(
					FVector(P0.X, -HalfT, P0.Y), FVector(P1.X, -HalfT, P1.Y),
					FVector(P1.X,  HalfT, P1.Y), FVector(P0.X,  HalfT, P0.Y),
					ArchInNormal, FVector2D(S0, 0), FVector2D(S1, 0), FVector2D(S1, vThick), FVector2D(S0, vThick));
			}
		}
		else if (LO.T < H2 - 0.1f)
		{
			EdgeBuilder.AddQuad(
				FVector(LO.L, -HalfT, LO.T), FVector(LO.R, -HalfT, LO.T),
				FVector(LO.R, HalfT, LO.T), FVector(LO.L, HalfT, LO.T),
				NormalBottom, FVector2D(u0, 0), FVector2D(u1, 0), FVector2D(u1, vThick), FVector2D(u0, vThick));
		}

		if (LO.B > -H2 + 0.1f)
		{
			EdgeBuilder.AddQuad(
				FVector(LO.L, -HalfT, LO.B), FVector(LO.R, -HalfT, LO.B),
				FVector(LO.R, HalfT, LO.B), FVector(LO.L, HalfT, LO.B),
				NormalTop, FVector2D(u0, 0), FVector2D(u1, 0), FVector2D(u1, vThick), FVector2D(u0, vThick));
		}

		const float JambHeight = FMath::Max(0.0f, SpringZ - LO.B);
		if (JambHeight > 0.1f)
		{
			const float vJamb = JambHeight * UVScale;
			if (LO.L > -HalfLen + 0.1f)
			{
				EdgeBuilder.AddQuad(
					FVector(LO.L, -HalfT, LO.B), FVector(LO.L, -HalfT, SpringZ),
					FVector(LO.L, HalfT, SpringZ), FVector(LO.L, HalfT, LO.B),
					FVector(1, 0, 0), FVector2D(0, 0), FVector2D(0, vJamb), FVector2D(vThick, vJamb), FVector2D(vThick, 0));
			}
			if (LO.R < HalfLen - 0.1f)
			{
				EdgeBuilder.AddQuad(
					FVector(LO.R, -HalfT, LO.B), FVector(LO.R, -HalfT, SpringZ),
					FVector(LO.R, HalfT, SpringZ), FVector(LO.R, HalfT, LO.B),
					FVector(-1, 0, 0), FVector2D(0, 0), FVector2D(0, vJamb), FVector2D(vThick, vJamb), FVector2D(vThick, 0));
			}
		}

		const float FT = LO.bGenerateFrame
			? FMath::Clamp(LO.FrameThickness, 1.0f, FMath::Min(OpW * 0.35f, OpH * 0.35f))
			: 0.0f;
		const float FY = HalfT + LO.FrameDepthOffset;

		// === 参数化门框/窗框占位体 ===
		if (LO.bGenerateFrame)
		{
			EmitAxisBox(FrameBuilder, LO.L, LO.L + FT, -FY, FY, LO.B, SpringZ);
			EmitAxisBox(FrameBuilder, LO.R - FT, LO.R, -FY, FY, LO.B, SpringZ);

			if (ArchPts.Num() >= 2)
			{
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

					FrameBuilder.AddQuadAutoUV(
						FVector(I0.X, FY, I0.Y), FVector(I1.X, FY, I1.Y),
						FVector(O1.X, FY, O1.Y), FVector(O0.X, FY, O0.Y),
						NormalFront, UVScale);
					FrameBuilder.AddQuadAutoUV(
						FVector(I0.X, -FY, I0.Y), FVector(I1.X, -FY, I1.Y),
						FVector(O1.X, -FY, O1.Y), FVector(O0.X, -FY, O0.Y),
						NormalBack, UVScale);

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
				EmitAxisBox(FrameBuilder, LO.L, LO.R, -FY, FY, LO.T - FT, LO.T);
			}

			if (LO.B > -H2 + 1.0f)
			{
				EmitAxisBox(FrameBuilder, LO.L - 2.0f, LO.R + 2.0f, -(FY + 1.5f), (FY + 1.5f), LO.B, LO.B + FT);
			}
		}

		// === 门扇 / 玻璃窗占位体 ===
		if (LO.FillType != EWallOpeningFillType::None)
		{
			const float ClearL = LO.L + FT;
			const float ClearR = LO.R - FT;
			const float ClearB = LO.B + (LO.bGenerateFrame && LO.B > -H2 + 1.0f ? FT : 0.0f);
			const float ClearT = (ArchPts.Num() >= 2 ? SpringZ : LO.T - FT);

			if (ClearR - ClearL > 4.0f && ClearT - ClearB > 4.0f)
			{
				if (LO.FillType == EWallOpeningFillType::DoorLeaf)
				{
					const float LeafW = ClearR - ClearL;
					const float LeafThick = 4.5f;
					const float SwingSign = LO.bFlipDoorSwing ? -1.0f : 1.0f;
					const float HingeY = SwingSign * FMath::Max(HalfT - 1.5f, 1.0f);
					const FVector HingePivot(ClearL, HingeY, 0.0f);
					const float AngleRad = FMath::DegreesToRadians(SwingSign * LO.DoorOpenAngle);
					const float CosA = FMath::Cos(AngleRad);
					const float SinA = FMath::Sin(AngleRad);

					auto RotateAroundHinge = [&](float LocalX, float LocalY) -> FVector
					{
						return FVector(
							HingePivot.X + LocalX * CosA - LocalY * SinA,
							HingePivot.Y + LocalX * SinA + LocalY * CosA,
							0.0f);
					};

					// 门扇从铰链向内缩 LeafThick，开启时向 SwingSign 方向无穿模旋出
					const float InwardY = -SwingSign * LeafThick;
					const FVector B0 = RotateAroundHinge(0.0f, 0.0f);
					const FVector B1 = RotateAroundHinge(LeafW, 0.0f);
					const FVector B2 = RotateAroundHinge(LeafW, InwardY);
					const FVector B3 = RotateAroundHinge(0.0f, InwardY);

					WallBuilderHelper::EmitOrientedBox(FillBuilder, B0, B1, B2, B3, ClearB, ClearT, UVScale);
					if (LO.bFillHasCollision)
					{
						WallBuilderHelper::AddOrientedConvexHull(ConvexBoxes, B0, B1, B2, B3, ClearB, ClearT);
					}

					// 门把手占位块（距底约 100cm，靠近非铰链侧）
					const float HandleZ = FMath::Clamp(ClearB + 100.0f, ClearB + 15.0f, ClearT - 15.0f);
					const float HandleX0 = FMath::Max(LeafW - 18.0f, LeafW * 0.65f);
					const float HandleX1 = FMath::Max(LeafW - 6.0f, HandleX0 + 4.0f);
					const FVector HB0 = RotateAroundHinge(HandleX0, SwingSign * 3.0f);
					const FVector HB1 = RotateAroundHinge(HandleX1, SwingSign * 3.0f);
					const FVector HB2 = RotateAroundHinge(HandleX1, InwardY - SwingSign * 3.0f);
					const FVector HB3 = RotateAroundHinge(HandleX0, InwardY - SwingSign * 3.0f);
					WallBuilderHelper::EmitOrientedBox(FrameBuilder, HB0, HB1, HB2, HB3, HandleZ - 2.0f, HandleZ + 2.0f, UVScale);
				}
				else if (LO.FillType == EWallOpeningFillType::GlassPane)
				{
					const float GlassHalfT = 1.2f;
					EmitAxisBox(FillBuilder, ClearL, ClearR, -GlassHalfT, GlassHalfT, ClearB, ClearT);

					// 拱形窗上部玻璃扇形补全
					if (ArchPts.Num() >= 2)
					{
						const FVector2D FanCenter(Cx, SpringZ);
						for (int32 k = 0; k < ArchPts.Num() - 1; ++k)
						{
							const FVector2D& P0 = ArchPts[k];
							const FVector2D& P1 = ArchPts[k + 1];
							FillBuilder.AddTriangle(
								FVector(FanCenter.X, GlassHalfT, FanCenter.Y),
								FVector(P0.X, GlassHalfT, P0.Y),
								FVector(P1.X, GlassHalfT, P1.Y),
								NormalFront,
								FVector2D(FanCenter.X * UVScale, FanCenter.Y * UVScale),
								FVector2D(P0.X * UVScale, P0.Y * UVScale),
								FVector2D(P1.X * UVScale, P1.Y * UVScale));
							FillBuilder.AddTriangle(
								FVector(FanCenter.X, -GlassHalfT, FanCenter.Y),
								FVector(P0.X, -GlassHalfT, P0.Y),
								FVector(P1.X, -GlassHalfT, P1.Y),
								NormalBack,
								FVector2D(FanCenter.X * UVScale, FanCenter.Y * UVScale),
								FVector2D(P0.X * UVScale, P0.Y * UVScale),
								FVector2D(P1.X * UVScale, P1.Y * UVScale));
						}
					}

					// 宽窗自动加一道竖向中梃提高白盒可读性
					if (LO.bGenerateFrame && ClearR - ClearL > 110.0f)
					{
						const float MullionHalf = FMath::Max(FT * 0.35f, 1.5f);
						EmitAxisBox(FrameBuilder, Cx - MullionHalf, Cx + MullionHalf, -(GlassHalfT + 1.5f), GlassHalfT + 1.5f, ClearB, ClearT);
					}

					if (LO.bFillHasCollision)
					{
						AddConvexSubBox(ClearL, ClearR, ClearL, ClearR, ClearB, ClearT);
					}
				}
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
		const float EndTopZ = EvalTopLocalZ(XEdge);
		const float EndTopV = (EndTopZ + H2) * UVScale;
		const float vThick = WallParams.Thickness * UVScale;
		const auto Side = GetSideOpening(XEdge);
		if (!Side.Key)
		{
			EdgeBuilder.AddQuad(
				FVector(XBack, -HalfT, -H2), FVector(XBack, -HalfT, EndTopZ),
				FVector(XFront, HalfT, EndTopZ), FVector(XFront, HalfT, -H2),
				Normal, FVector2D(0, 0), FVector2D(0, EndTopV), FVector2D(vThick, EndTopV), FVector2D(vThick, 0));
		}
		else
		{
			const FLocalOp& LO = Side.Value;
			if (LO.B > -H2 + 0.1f)
			{
				const float vB = (LO.B + H2) * UVScale;
				EdgeBuilder.AddQuad(
					FVector(XBack, -HalfT, -H2), FVector(XBack, -HalfT, LO.B),
					FVector(XFront, HalfT, LO.B), FVector(XFront, HalfT, -H2),
					Normal, FVector2D(0, 0), FVector2D(0, vB), FVector2D(vThick, vB), FVector2D(vThick, 0));
			}
			if (LO.T < EndTopZ - 0.1f)
			{
				const float vT = (LO.T + H2) * UVScale;
				EdgeBuilder.AddQuad(
					FVector(XBack, -HalfT, LO.T), FVector(XBack, -HalfT, EndTopZ),
					FVector(XFront, HalfT, EndTopZ), FVector(XFront, HalfT, LO.T),
					Normal, FVector2D(0, vT), FVector2D(0, EndTopV), FVector2D(vThick, EndTopV), FVector2D(vThick, vT));
			}
		}
	};

	EmitEndCap(-HalfLen, StartMiterOffset, NormalLeft);
	EmitEndCap(HalfLen, EndMiterOffset, NormalRight);

	FinalizeMeshSections(OuterBuilder, InnerBuilder, EdgeBuilder, FrameBuilder, FillBuilder, ConvexBoxes);
}

void AWorldCreationWallActor::RebuildCurvedMesh()
{
	const float ChordLen = GetWallLength();
	const float L = ChordLen * 0.5f;
	const float S = FMath::Clamp(WallParams.CurveArcOffset, -L * 1.8f, L * 1.8f);
	const float AbsS = FMath::Abs(S);
	const float R = (L * L + AbsS * AbsS) / (2.0f * FMath::Max(AbsS, 0.5f));
	const float TotalArc = GetWallArcLength();
	if (TotalArc < 1.0f)
	{
		RebuildStraightMesh();
		return;
	}

	// 避免墙厚大于曲率半径导致内弧自交
	const float HalfT = FMath::Min(WallParams.Thickness * 0.5f, FMath::Max(R - 1.5f, 0.5f));
	const float H = FMath::Max(WallParams.Height, 1.0f);
	const float H2 = H * 0.5f;
	const int32 Segs = FMath::Clamp(WallParams.ArcSegments, 4, 64);
	const float UVScale = FWorldCreationMeshBuilder::DefaultUVScale;

	FWorldCreationMeshBuilder OuterBuilder;
	FWorldCreationMeshBuilder InnerBuilder;
	FWorldCreationMeshBuilder EdgeBuilder;
	FWorldCreationMeshBuilder FrameBuilder;
	FWorldCreationMeshBuilder FillBuilder;
	TArray<TArray<FVector>> ConvexBoxes;

	struct FCurvedOp
	{
		float SL = 0.0f;
		float SR = 0.0f;
		float B = 0.0f;
		float T = 0.0f;
		bool bGenerateFrame = false;
		float FrameThickness = 6.0f;
		float FrameDepthOffset = 2.5f;
		EWallOpeningFillType FillType = EWallOpeningFillType::None;
		float DoorOpenAngle = 45.0f;
		bool bFlipDoorSwing = false;
		bool bFillHasCollision = false;
	};
	TArray<FCurvedOp> LocalOps;
	for (const FWallOpening& Op : Openings)
	{
		const float SL = FMath::Clamp(Op.Position - Op.Width * 0.5f, 0.0f, TotalArc);
		const float SR = FMath::Clamp(Op.Position + Op.Width * 0.5f, 0.0f, TotalArc);
		const float B = FMath::Clamp(Op.ZOffset - H2, -H2, H2);
		const float T = FMath::Clamp(Op.ZOffset + Op.Height - H2, -H2, H2);
		if (SR - SL > 1.0f && T - B > 1.0f)
		{
			FCurvedOp CO;
			CO.SL = SL;
			CO.SR = SR;
			CO.B = B;
			CO.T = T;
			CO.bGenerateFrame = Op.bGenerateFrame;
			CO.FrameThickness = FMath::Clamp(Op.FrameThickness, 1.0f, 30.0f);
			CO.FrameDepthOffset = FMath::Clamp(Op.FrameDepthOffset, 0.0f, 20.0f);
			CO.FillType = Op.FillType;
			CO.DoorOpenAngle = FMath::Clamp(Op.DoorOpenAngle, 0.0f, 135.0f);
			CO.bFlipDoorSwing = Op.bFlipDoorSwing;
			CO.bFillHasCollision = Op.bFillHasCollision;
			LocalOps.Add(CO);
		}
	}

	// 沿弧长合并均匀分段点与门洞起止断点
	TArray<float> SBreaks;
	SBreaks.Reserve(Segs + 1 + LocalOps.Num() * 2);
	for (int32 i = 0; i <= Segs; ++i)
	{
		SBreaks.Add(TotalArc * (static_cast<float>(i) / static_cast<float>(Segs)));
	}
	for (const FCurvedOp& CO : LocalOps)
	{
		SBreaks.Add(CO.SL);
		SBreaks.Add(CO.SR);
	}
	SBreaks.Sort();

	TArray<float> CleanBreaks;
	CleanBreaks.Reserve(SBreaks.Num());
	for (float SVal : SBreaks)
	{
		if (CleanBreaks.Num() == 0 || SVal - CleanBreaks.Last() > 0.25f)
		{
			CleanBreaks.Add(SVal);
		}
	}
	if (CleanBreaks.Num() < 2)
	{
		RebuildStraightMesh();
		return;
	}

	auto FindOverlappingOp = [&](float S0, float S1) -> int32
	{
		const float SMid = (S0 + S1) * 0.5f;
		for (int32 i = 0; i < LocalOps.Num(); ++i)
		{
			if (SMid > LocalOps[i].SL + 0.05f && SMid < LocalOps[i].SR - 0.05f)
			{
				return i;
			}
		}
		return INDEX_NONE;
	};

	const float VThick = (HalfT * 2.0f) * UVScale;
	auto EmitCurvedWallBand = [&](float S0, float S1, float ZBot, float ZTop, bool bEmitTop, bool bEmitBottom, bool bAddHull)
	{
		if (ZTop - ZBot < 0.2f || S1 - S0 < 0.1f) return;

		FVector Tan0, Norm0, Tan1, Norm1;
		const FVector C0 = EvaluateLocalCenterline(S0, &Tan0, &Norm0);
		const FVector C1 = EvaluateLocalCenterline(S1, &Tan1, &Norm1);
		const FVector MidNorm = (Norm0 + Norm1).GetSafeNormal();

		const FVector O0 = C0 + Norm0 * HalfT;
		const FVector O1 = C1 + Norm1 * HalfT;
		const FVector I0 = C0 - Norm0 * HalfT;
		const FVector I1 = C1 - Norm1 * HalfT;

		const float U0 = S0 * UVScale;
		const float U1 = S1 * UVScale;
		const float VB = (ZBot + H2) * UVScale;
		const float VT = (ZTop + H2) * UVScale;

		OuterBuilder.AddQuad(
			FVector(O0.X, O0.Y, ZBot), FVector(O1.X, O1.Y, ZBot),
			FVector(O1.X, O1.Y, ZTop), FVector(O0.X, O0.Y, ZTop),
			MidNorm, FVector2D(U0, VB), FVector2D(U1, VB), FVector2D(U1, VT), FVector2D(U0, VT));

		InnerBuilder.AddQuad(
			FVector(I0.X, I0.Y, ZBot), FVector(I1.X, I1.Y, ZBot),
			FVector(I1.X, I1.Y, ZTop), FVector(I0.X, I0.Y, ZTop),
			-MidNorm, FVector2D(U0, VB), FVector2D(U1, VB), FVector2D(U1, VT), FVector2D(U0, VT));

		if (bEmitTop)
		{
			EdgeBuilder.AddQuad(
				FVector(I0.X, I0.Y, ZTop), FVector(I1.X, I1.Y, ZTop),
				FVector(O1.X, O1.Y, ZTop), FVector(O0.X, O0.Y, ZTop),
				FVector::UpVector, FVector2D(U0, 0), FVector2D(U1, 0), FVector2D(U1, VThick), FVector2D(U0, VThick));
		}
		if (bEmitBottom)
		{
			EdgeBuilder.AddQuad(
				FVector(I0.X, I0.Y, ZBot), FVector(I1.X, I1.Y, ZBot),
				FVector(O1.X, O1.Y, ZBot), FVector(O0.X, O0.Y, ZBot),
				FVector::DownVector, FVector2D(U0, 0), FVector2D(U1, 0), FVector2D(U1, VThick), FVector2D(U0, VThick));
		}
		if (bAddHull)
		{
			WallBuilderHelper::AddOrientedConvexHull(ConvexBoxes, I0, I1, O1, O0, ZBot, ZTop);
		}
	};

	for (int32 i = 0; i < CleanBreaks.Num() - 1; ++i)
	{
		const float S0 = CleanBreaks[i];
		const float S1 = CleanBreaks[i + 1];
		const int32 OpIdx = FindOverlappingOp(S0, S1);
		if (OpIdx != INDEX_NONE)
		{
			const FCurvedOp& CO = LocalOps[OpIdx];
			if (CO.B > -H2 + 0.1f)
			{
				EmitCurvedWallBand(S0, S1, -H2, CO.B, true, true, true);
			}
			if (CO.T < H2 - 0.1f)
			{
				EmitCurvedWallBand(S0, S1, CO.T, H2, true, true, true);
			}
		}
		else
		{
			EmitCurvedWallBand(S0, S1, -H2, H2, true, true, true);
		}
	}

	// 起止端面
	{
		FVector TanStart, NormStart, TanEnd, NormEnd;
		const FVector CS = EvaluateLocalCenterline(0.0f, &TanStart, &NormStart);
		const FVector CE = EvaluateLocalCenterline(TotalArc, &TanEnd, &NormEnd);
		const FVector OS = CS + NormStart * HalfT;
		const FVector IS = CS - NormStart * HalfT;
		const FVector OE = CE + NormEnd * HalfT;
		const FVector IE = CE - NormEnd * HalfT;

		EdgeBuilder.AddQuad(
			FVector(IS.X, IS.Y, -H2), FVector(IS.X, IS.Y, H2),
			FVector(OS.X, OS.Y, H2), FVector(OS.X, OS.Y, -H2),
			-TanStart, FVector2D(0, 0), FVector2D(0, H * UVScale), FVector2D(VThick, H * UVScale), FVector2D(VThick, 0));
		EdgeBuilder.AddQuad(
			FVector(IE.X, IE.Y, -H2), FVector(IE.X, IE.Y, H2),
			FVector(OE.X, OE.Y, H2), FVector(OE.X, OE.Y, -H2),
			TanEnd, FVector2D(0, 0), FVector2D(0, H * UVScale), FVector2D(VThick, H * UVScale), FVector2D(VThick, 0));
	}

	// 弧形门洞左右侧壁、门窗框与占位体
	for (const FCurvedOp& CO : LocalOps)
	{
		FVector TanL, NormL, TanR, NormR;
		const FVector CL = EvaluateLocalCenterline(CO.SL, &TanL, &NormL);
		const FVector CR = EvaluateLocalCenterline(CO.SR, &TanR, &NormR);
		const float JambH = CO.T - CO.B;
		const float VJamb = JambH * UVScale;

		if (CO.SL > 0.25f)
		{
			const FVector OL = CL + NormL * HalfT;
			const FVector IL = CL - NormL * HalfT;
			EdgeBuilder.AddQuad(
				FVector(IL.X, IL.Y, CO.B), FVector(IL.X, IL.Y, CO.T),
				FVector(OL.X, OL.Y, CO.T), FVector(OL.X, OL.Y, CO.B),
				TanL, FVector2D(0, 0), FVector2D(0, VJamb), FVector2D(VThick, VJamb), FVector2D(VThick, 0));
		}
		if (CO.SR < TotalArc - 0.25f)
		{
			const FVector OR = CR + NormR * HalfT;
			const FVector IR = CR - NormR * HalfT;
			EdgeBuilder.AddQuad(
				FVector(IR.X, IR.Y, CO.B), FVector(IR.X, IR.Y, CO.T),
				FVector(OR.X, OR.Y, CO.T), FVector(OR.X, OR.Y, CO.B),
				-TanR, FVector2D(0, 0), FVector2D(0, VJamb), FVector2D(VThick, VJamb), FVector2D(VThick, 0));
		}

		const float FT = CO.bGenerateFrame ? FMath::Clamp(CO.FrameThickness, 1.0f, FMath::Min((CO.SR - CO.SL) * 0.35f, JambH * 0.35f)) : 0.0f;
		const float FY = HalfT + CO.FrameDepthOffset;

		if (CO.bGenerateFrame)
		{
			// 两侧竖框
			WallBuilderHelper::EmitOrientedBox(
				FrameBuilder,
				CL - NormL * FY, CL + TanL * FT - NormL * FY, CL + TanL * FT + NormL * FY, CL + NormL * FY,
				CO.B, CO.T, UVScale);
			WallBuilderHelper::EmitOrientedBox(
				FrameBuilder,
				CR - TanR * FT - NormR * FY, CR - NormR * FY, CR + NormR * FY, CR - TanR * FT + NormR * FY,
				CO.B, CO.T, UVScale);

			// 沿弧顶框与窗台框
			for (int32 i = 0; i < CleanBreaks.Num() - 1; ++i)
			{
				const float A0 = CleanBreaks[i];
				const float A1 = CleanBreaks[i + 1];
				if (A0 >= CO.SL - 0.05f && A1 <= CO.SR + 0.05f)
				{
					FVector T0, N0, T1, N1;
					const FVector P0 = EvaluateLocalCenterline(A0, &T0, &N0);
					const FVector P1 = EvaluateLocalCenterline(A1, &T1, &N1);
					WallBuilderHelper::EmitOrientedBox(
						FrameBuilder,
						P0 - N0 * FY, P1 - N1 * FY, P1 + N1 * FY, P0 + N0 * FY,
						CO.T - FT, CO.T, UVScale);
					if (CO.B > -H2 + 1.0f)
					{
						const float SillY = FY + 1.5f;
						WallBuilderHelper::EmitOrientedBox(
							FrameBuilder,
							P0 - N0 * SillY, P1 - N1 * SillY, P1 + N1 * SillY, P0 + N0 * SillY,
							CO.B, CO.B + FT, UVScale);
					}
				}
			}
		}

		// 弧形门洞门扇 / 弧面玻璃占位
		if (CO.FillType != EWallOpeningFillType::None)
		{
			const float ClearB = CO.B + (CO.bGenerateFrame && CO.B > -H2 + 1.0f ? FT : 0.0f);
			const float ClearT = CO.T - FT;
			if (ClearT - ClearB > 4.0f)
			{
				if (CO.FillType == EWallOpeningFillType::GlassPane)
				{
					const float GlassHalfT = 1.2f;
					for (int32 i = 0; i < CleanBreaks.Num() - 1; ++i)
					{
						const float A0 = CleanBreaks[i];
						const float A1 = CleanBreaks[i + 1];
						if (A0 >= CO.SL - 0.05f && A1 <= CO.SR + 0.05f)
						{
							FVector T0, N0, T1, N1;
							const FVector P0 = EvaluateLocalCenterline(A0, &T0, &N0);
							const FVector P1 = EvaluateLocalCenterline(A1, &T1, &N1);
							WallBuilderHelper::EmitOrientedBox(
								FillBuilder,
								P0 - N0 * GlassHalfT, P1 - N1 * GlassHalfT, P1 + N1 * GlassHalfT, P0 + N0 * GlassHalfT,
								ClearB, ClearT, UVScale);
							if (CO.bFillHasCollision)
							{
								WallBuilderHelper::AddOrientedConvexHull(
									ConvexBoxes,
									P0 - N0 * GlassHalfT, P1 - N1 * GlassHalfT, P1 + N1 * GlassHalfT, P0 + N0 * GlassHalfT,
									ClearB, ClearT);
							}
						}
					}
				}
				else if (CO.FillType == EWallOpeningFillType::DoorLeaf)
				{
					const FVector ChordDir = (CR - CL).GetSafeNormal2D();
					const float ChordSpan = FMath::Max(FVector::Dist2D(CL, CR) - FT * 2.0f, 4.0f);
					const FVector ChordNorm(-ChordDir.Y, ChordDir.X, 0.0f);
					const float SwingSign = CO.bFlipDoorSwing ? -1.0f : 1.0f;
					const FVector HingePivot = CL + ChordDir * FT + ChordNorm * (SwingSign * FMath::Max(HalfT - 1.5f, 1.0f));
					const float AngleRad = FMath::DegreesToRadians(SwingSign * CO.DoorOpenAngle);
					const FVector LeafDir = (ChordDir * FMath::Cos(AngleRad) + ChordNorm * FMath::Sin(AngleRad)).GetSafeNormal();
					const FVector LeafThickDir = FVector(-LeafDir.Y, LeafDir.X, 0.0f) * (-SwingSign * 4.5f);

					const FVector B0 = HingePivot;
					const FVector B1 = HingePivot + LeafDir * ChordSpan;
					const FVector B2 = B1 + LeafThickDir;
					const FVector B3 = B0 + LeafThickDir;
					WallBuilderHelper::EmitOrientedBox(FillBuilder, B0, B1, B2, B3, ClearB, ClearT, UVScale);
					if (CO.bFillHasCollision)
					{
						WallBuilderHelper::AddOrientedConvexHull(ConvexBoxes, B0, B1, B2, B3, ClearB, ClearT);
					}
				}
			}
		}
	}

	FinalizeMeshSections(OuterBuilder, InnerBuilder, EdgeBuilder, FrameBuilder, FillBuilder, ConvexBoxes);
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

void AWorldCreationWallActor::GatherAllWalls(UWorld* World, const AWorldCreationWallActor* IgnoreWall, TArray<AWorldCreationWallActor*>& OutWalls)
{
	OutWalls.Reset();
	if (!World)
	{
		return;
	}
	for (TActorIterator<AWorldCreationWallActor> It(World); It; ++It)
	{
		AWorldCreationWallActor* Wall = *It;
		if (!Wall || Wall == IgnoreWall || !IsValid(Wall) || Wall->HasAnyFlags(RF_Transient))
		{
			continue;
		}
		OutWalls.Add(Wall);
	}
}

void AWorldCreationWallActor::ComputeMiterAnglesAgainstSnapshot(const TArray<AWorldCreationWallActor*>& AllWalls, float& OutStart, float& OutEnd) const
{
	OutStart = WallParams.StartMiterAngle;
	OutEnd = WallParams.EndMiterAngle;

	if (IsCurvedWall())
	{
		OutStart = 0.0f;
		OutEnd = 0.0f;
		return;
	}
	if (!WallParams.bAutoMiter)
	{
		return;
	}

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

	for (AWorldCreationWallActor* OtherWall : AllWalls)
	{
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

			if (!OtherDirAtJoint.IsNearlyZero() && !OtherWall->IsCurvedWall())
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

			if (!OtherDirAtJoint.IsNearlyZero() && !OtherWall->IsCurvedWall())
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
	OutStart = (StartConnCount == 1) ? StartMiter : 0.0f;
	OutEnd = (EndConnCount == 1) ? EndMiter : 0.0f;
}

bool AWorldCreationWallActor::RefreshMiterAnglesFromSnapshot(const TArray<AWorldCreationWallActor*>& AllWalls)
{
	float NewStart = WallParams.StartMiterAngle;
	float NewEnd = WallParams.EndMiterAngle;
	ComputeMiterAnglesAgainstSnapshot(AllWalls, NewStart, NewEnd);

	const bool bChanged = !FMath::IsNearlyEqual(WallParams.StartMiterAngle, NewStart, 0.01f)
		|| !FMath::IsNearlyEqual(WallParams.EndMiterAngle, NewEnd, 0.01f);
	if (bChanged)
	{
#if WITH_EDITOR
		Modify();
#endif
		WallParams.StartMiterAngle = NewStart;
		WallParams.EndMiterAngle = NewEnd;
	}
	return bChanged;
}

void AWorldCreationWallActor::UpdateMiterAngles()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		if (IsCurvedWall())
		{
			WallParams.StartMiterAngle = 0.0f;
			WallParams.EndMiterAngle = 0.0f;
		}
		return;
	}
	TArray<AWorldCreationWallActor*> AllWalls;
	GatherAllWalls(World, nullptr, AllWalls);
	RefreshMiterAnglesFromSnapshot(AllWalls);
}

void AWorldCreationWallActor::UpdateWallAndNeighbors(AWorldCreationWallActor* TargetWall, UWorld* World)
{
	if (!TargetWall || !World)
	{
		return;
	}
	TArray<AWorldCreationWallActor*> Targets;
	Targets.Add(TargetWall);
	UpdateWallsAndNeighborsBatch(Targets, World);
}

void AWorldCreationWallActor::UpdateWallsAndNeighborsBatch(const TArray<AWorldCreationWallActor*>& TargetWalls, UWorld* World)
{
	if (!World || TargetWalls.Num() == 0)
	{
		return;
	}

	TArray<AWorldCreationWallActor*> ValidTargets;
	ValidTargets.Reserve(TargetWalls.Num());
	TSet<AWorldCreationWallActor*> TargetSet;
	TargetSet.Reserve(TargetWalls.Num());
	for (AWorldCreationWallActor* W : TargetWalls)
	{
		if (W && IsValid(W) && !W->HasAnyFlags(RF_Transient) && !TargetSet.Contains(W))
		{
			TargetSet.Add(W);
			ValidTargets.Add(W);
		}
	}
	if (ValidTargets.Num() == 0)
	{
		return;
	}

	// Single world snapshot for all target/neighbor miter updates (old code rescanned the world per wall and per neighbor).
	TArray<AWorldCreationWallActor*> AllWalls;
	GatherAllWalls(World, nullptr, AllWalls);

	TArray<FVector> TargetStarts;
	TArray<FVector> TargetEnds;
	TArray<float> TargetThresholds;
	TargetStarts.Reserve(ValidTargets.Num());
	TargetEnds.Reserve(ValidTargets.Num());
	TargetThresholds.Reserve(ValidTargets.Num());

	// 1. 目标墙：刷新斜切并完整重建（同时用于恢复拖拽期间延后的碰撞）
	for (AWorldCreationWallActor* Target : ValidTargets)
	{
		Target->RefreshMiterAnglesFromSnapshot(AllWalls);
		Target->RebuildMesh();
		TargetStarts.Add(Target->WallParams.StartPoint);
		TargetEnds.Add(Target->WallParams.EndPoint);
		TargetThresholds.Add(Target->WallParams.Thickness * 1.5f);
	}

	// 2. 邻墙：仅斜切角实际变化时才 Modify + 重建，避免无意义的事务快照与网格/碰撞重建
	for (AWorldCreationWallActor* OtherWall : AllWalls)
	{
		if (!OtherWall || !IsValid(OtherWall) || OtherWall->HasAnyFlags(RF_Transient) || TargetSet.Contains(OtherWall))
		{
			continue;
		}

		const FWallParameters& OtherParams = OtherWall->GetWallParameters();
		bool bAdjacent = false;
		for (int32 i = 0; i < ValidTargets.Num(); ++i)
		{
			if (OtherParams.FloorLevel != ValidTargets[i]->WallParams.FloorLevel)
			{
				continue;
			}
			const float Threshold = TargetThresholds[i];
			if (AreWallEndpointsConnected(TargetStarts[i], OtherParams.StartPoint, Threshold) ||
				AreWallEndpointsConnected(TargetStarts[i], OtherParams.EndPoint, Threshold) ||
				AreWallEndpointsConnected(TargetEnds[i], OtherParams.StartPoint, Threshold) ||
				AreWallEndpointsConnected(TargetEnds[i], OtherParams.EndPoint, Threshold))
			{
				bAdjacent = true;
				break;
			}
		}
		if (!bAdjacent)
		{
			continue;
		}

		if (OtherWall->RefreshMiterAnglesFromSnapshot(AllWalls))
		{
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

	TArray<AWorldCreationWallActor*> AllWalls;
	GatherAllWalls(World, IgnoreWall, AllWalls);

	const float Threshold = RemovedParams.Thickness * 1.5f;
	for (AWorldCreationWallActor* OtherWall : AllWalls)
	{
		if (!OtherWall || !IsValid(OtherWall) || OtherWall->HasAnyFlags(RF_Transient))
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
			if (OtherWall->RefreshMiterAnglesFromSnapshot(AllWalls))
			{
				OtherWall->RebuildMesh();
			}
		}
	}
}
