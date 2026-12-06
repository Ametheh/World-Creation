// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationStairActor.h"
#include "WorldCreationMeshBuilder.h"
#include "ProceduralMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Materials/Material.h"
#include "MaterialDomain.h"

namespace StairBuilderUtil
{
	/**
	 * 在局部坐标系中沿指定起点、前进方向与右方向生成一段楼梯跑段（支持 Solid 与 OpenSlab，以及斜坡/台阶凸包）
	 */
	static void BuildFlight(
		FWorldCreationMeshBuilder& Builder,
		TArray<TArray<FVector>>& OutHulls,
		const FVector& OriginXY,
		const FVector& Forward,
		const FVector& Right,
		float FlightRun,
		float Width,
		float StartZ,
		float EndZ,
		int32 Steps,
		EWorldCreationStairStyle Style,
		float SlabThickness,
		bool bUseRampCollision,
		FBox& InOutBounds)
	{
		if (FlightRun < 1.0f || Steps < 1 || Width < 1.0f) return;

		const float HalfW = Width * 0.5f;
		const float StepDepth = FlightRun / static_cast<float>(Steps);
		const float StepHeight = (EndZ - StartZ) / static_cast<float>(Steps);
		const float UVScale = FWorldCreationMeshBuilder::DefaultUVScale;
		const bool bOpen = (Style == EWorldCreationStairStyle::OpenSlab);
		const float SlabT = FMath::Max(SlabThickness, 6.0f);

		auto MakePt = [&](float Dist, float Lat, float Z) -> FVector
		{
			const FVector P = OriginXY + Forward * Dist + Right * Lat + FVector(0.0f, 0.0f, Z);
			InOutBounds += P;
			return P;
		};

		auto EvalUndersideZ = [&](float Dist) -> float
		{
			if (!bOpen) return 0.0f;
			const float T = FMath::Clamp(Dist / FlightRun, 0.0f, 1.0f);
			const float SlopeZ = FMath::Lerp(StartZ, EndZ, T);
			return FMath::Max(0.0f, SlopeZ - SlabT);
		};

		for (int32 i = 0; i < Steps; ++i)
		{
			const float D0 = static_cast<float>(i) * StepDepth;
			const float D1 = static_cast<float>(i + 1) * StepDepth;
			const float Z0 = StartZ + static_cast<float>(i) * StepHeight;
			const float Z1 = StartZ + static_cast<float>(i + 1) * StepHeight;
			const float ZBot0 = EvalUndersideZ(D0);
			const float ZBot1 = EvalUndersideZ(D1);

			// 1. 踏面 (+Z)
			Builder.AddQuad(
				MakePt(D0, -HalfW, Z1), MakePt(D0, HalfW, Z1),
				MakePt(D1, HalfW, Z1), MakePt(D1, -HalfW, Z1),
				FVector::UpVector,
				FVector2D(D0 * UVScale, 0.0f),
				FVector2D(D0 * UVScale, Width * UVScale),
				FVector2D(D1 * UVScale, Width * UVScale),
				FVector2D(D1 * UVScale, 0.0f));

			// 2. 踢面 (-Forward)
			Builder.AddQuad(
				MakePt(D0, -HalfW, Z0), MakePt(D0, HalfW, Z0),
				MakePt(D0, HalfW, Z1), MakePt(D0, -HalfW, Z1),
				-Forward,
				FVector2D(0.0f, Z0 * UVScale),
				FVector2D(Width * UVScale, Z0 * UVScale),
				FVector2D(Width * UVScale, Z1 * UVScale),
				FVector2D(0.0f, Z1 * UVScale));

			// 3. 左侧立面 (-Right)
			Builder.AddQuad(
				MakePt(D0, -HalfW, ZBot0), MakePt(D1, -HalfW, ZBot1),
				MakePt(D1, -HalfW, Z1), MakePt(D0, -HalfW, Z1),
				-Right,
				FVector2D(D0 * UVScale, ZBot0 * UVScale),
				FVector2D(D1 * UVScale, ZBot1 * UVScale),
				FVector2D(D1 * UVScale, Z1 * UVScale),
				FVector2D(D0 * UVScale, Z1 * UVScale));

			// 4. 右侧立面 (+Right)
			Builder.AddQuad(
				MakePt(D0, HalfW, ZBot0), MakePt(D1, HalfW, ZBot1),
				MakePt(D1, HalfW, Z1), MakePt(D0, HalfW, Z1),
				Right,
				FVector2D(D0 * UVScale, ZBot0 * UVScale),
				FVector2D(D1 * UVScale, ZBot1 * UVScale),
				FVector2D(D1 * UVScale, Z1 * UVScale),
				FVector2D(D0 * UVScale, Z1 * UVScale));

			if (bOpen)
			{
				// 悬挑斜底面
				const FVector P00 = MakePt(D0, -HalfW, ZBot0);
				const FVector P10 = MakePt(D1, -HalfW, ZBot1);
				const FVector P11 = MakePt(D1, HalfW, ZBot1);
				const FVector P01 = MakePt(D0, HalfW, ZBot0);
				FVector UnderNorm = FVector::CrossProduct(P10 - P00, P01 - P00).GetSafeNormal();
				if (UnderNorm.Z > 0.0f) UnderNorm = -UnderNorm;
				if (UnderNorm.IsNearlyZero()) UnderNorm = FVector::DownVector;
				Builder.AddQuadAutoUV(P00, P10, P11, P01, UnderNorm, UVScale);
			}
		}

		// 底面（Solid）
		if (!bOpen)
		{
			Builder.AddQuad(
				MakePt(0.0f, -HalfW, 0.0f), MakePt(FlightRun, -HalfW, 0.0f),
				MakePt(FlightRun, HalfW, 0.0f), MakePt(0.0f, HalfW, 0.0f),
				FVector::DownVector,
				FVector2D(0.0f, 0.0f),
				FVector2D(FlightRun * UVScale, 0.0f),
				FVector2D(FlightRun * UVScale, Width * UVScale),
				FVector2D(0.0f, Width * UVScale));
		}
		else if (StartZ > 0.1f)
		{
			// 悬挑第二跑的起始下缘封口
			const float ZBotStart = EvalUndersideZ(0.0f);
			if (StartZ - ZBotStart > 0.2f)
			{
				Builder.AddQuadAutoUV(
					MakePt(0.0f, -HalfW, ZBotStart), MakePt(0.0f, HalfW, ZBotStart),
					MakePt(0.0f, HalfW, StartZ), MakePt(0.0f, -HalfW, StartZ),
					-Forward, UVScale);
			}
		}

		// 背面封口 (+Forward)
		const float BackBotZ = EvalUndersideZ(FlightRun);
		if (EndZ - BackBotZ > 0.2f)
		{
			Builder.AddQuad(
				MakePt(FlightRun, -HalfW, BackBotZ), MakePt(FlightRun, HalfW, BackBotZ),
				MakePt(FlightRun, HalfW, EndZ), MakePt(FlightRun, -HalfW, EndZ),
				Forward,
				FVector2D(0.0f, BackBotZ * UVScale),
				FVector2D(Width * UVScale, BackBotZ * UVScale),
				FVector2D(Width * UVScale, EndZ * UVScale),
				FVector2D(0.0f, EndZ * UVScale));
		}

		// 凸包碰撞
		if (bUseRampCollision)
		{
			const float Bot0 = EvalUndersideZ(0.0f);
			const float Bot1 = EvalUndersideZ(FlightRun);
			TArray<FVector> Hull = {
				MakePt(0.0f,      -HalfW, Bot0),
				MakePt(0.0f,       HalfW, Bot0),
				MakePt(0.0f,      -HalfW, StartZ),
				MakePt(0.0f,       HalfW, StartZ),
				MakePt(FlightRun, -HalfW, Bot1),
				MakePt(FlightRun,  HalfW, Bot1),
				MakePt(FlightRun, -HalfW, EndZ),
				MakePt(FlightRun,  HalfW, EndZ)
			};
			OutHulls.Add(MoveTemp(Hull));
		}
		else
		{
			for (int32 i = 0; i < Steps; ++i)
			{
				const float D0 = static_cast<float>(i) * StepDepth;
				const float D1 = static_cast<float>(i + 1) * StepDepth;
				const float Z1 = StartZ + static_cast<float>(i + 1) * StepHeight;
				const float ZB0 = EvalUndersideZ(D0);
				const float ZB1 = EvalUndersideZ(D1);
				TArray<FVector> StepHull = {
					MakePt(D0, -HalfW, ZB0), MakePt(D1, -HalfW, ZB1),
					MakePt(D1,  HalfW, ZB1), MakePt(D0,  HalfW, ZB0),
					MakePt(D0, -HalfW, Z1),  MakePt(D1, -HalfW, Z1),
					MakePt(D1,  HalfW, Z1),  MakePt(D0,  HalfW, Z1)
				};
				OutHulls.Add(MoveTemp(StepHull));
			}
		}
	}

	/** 生成轴对齐休息平台盒体（Solid 落地或 OpenSlab 悬挑） */
	static void BuildLandingBox(
		FWorldCreationMeshBuilder& Builder,
		TArray<TArray<FVector>>& OutHulls,
		float MinX, float MaxX,
		float MinY, float MaxY,
		float TopZ,
		EWorldCreationStairStyle Style,
		float SlabThickness,
		FBox& InOutBounds)
	{
		if (MaxX - MinX < 1.0f || MaxY - MinY < 1.0f || TopZ < 1.0f) return;
		const float BotZ = (Style == EWorldCreationStairStyle::OpenSlab)
			? FMath::Max(0.0f, TopZ - FMath::Max(SlabThickness, 6.0f))
			: 0.0f;
		const float UVScale = FWorldCreationMeshBuilder::DefaultUVScale;

		const FVector B0(MinX, MinY, BotZ), B1(MaxX, MinY, BotZ), B2(MaxX, MaxY, BotZ), B3(MinX, MaxY, BotZ);
		const FVector T0(MinX, MinY, TopZ), T1(MaxX, MinY, TopZ), T2(MaxX, MaxY, TopZ), T3(MinX, MaxY, TopZ);
		InOutBounds += B0;
		InOutBounds += T2;

		Builder.AddQuadAutoUV(B0, B1, T1, T0, FVector( 0, -1,  0), UVScale);
		Builder.AddQuadAutoUV(B1, B2, T2, T1, FVector( 1,  0,  0), UVScale);
		Builder.AddQuadAutoUV(B2, B3, T3, T2, FVector( 0,  1,  0), UVScale);
		Builder.AddQuadAutoUV(B3, B0, T0, T3, FVector(-1,  0,  0), UVScale);
		Builder.AddQuadAutoUV(T0, T1, T2, T3, FVector( 0,  0,  1), UVScale);
		Builder.AddQuadAutoUV(B3, B2, B1, B0, FVector( 0,  0, -1), UVScale);

		TArray<FVector> Hull = { B0, B1, B2, B3, T0, T1, T2, T3 };
		OutHulls.Add(MoveTemp(Hull));
	}

	/** 计算 L 型与 U 型共享的局部跑段几何尺寸 */
	struct FLULayout
	{
		float HalfRun = 50.0f;
		float HalfW = 60.0f;
		float Width = 120.0f;
		float TurnSign = 1.0f;
		int32 N1 = 5;
		int32 N2 = 5;
		float LandingZ = 75.0f;
		float Flight1Run = 120.0f;
		float Flight2Run = 120.0f;
		float LandingX0 = 0.0f;
		float LandingX1 = 120.0f;
		float LandingYMin = -60.0f;
		float LandingYMax = 60.0f;
		float SecondFlightCenterY = 0.0f;
	};

	static FLULayout ComputeLULayout(const FStairParameters& P, float RunLength)
	{
		FLULayout L;
		L.HalfRun = RunLength * 0.5f;
		L.Width = FMath::Max(P.Width, 10.0f);
		L.HalfW = L.Width * 0.5f;
		L.TurnSign = P.bTurnRight ? 1.0f : -1.0f;

		const int32 TotalN = FMath::Max(P.StepCount, 2);
		L.N1 = FMath::Clamp(FMath::RoundToInt(static_cast<float>(TotalN) * FMath::Clamp(P.FirstFlightStepRatio, 0.2f, 0.8f)), 1, TotalN - 1);
		L.N2 = TotalN - L.N1;
		L.LandingZ = P.TotalHeight * (static_cast<float>(L.N1) / static_cast<float>(TotalN));

		const float LandDepth = FMath::Max(P.LandingDepth, L.Width);
		L.Flight1Run = FMath::Max(RunLength - LandDepth, RunLength * 0.45f);
		const float StepDepth = L.Flight1Run / static_cast<float>(L.N1);
		L.Flight2Run = StepDepth * static_cast<float>(L.N2);

		L.LandingX0 = -L.HalfRun + L.Flight1Run;
		L.LandingX1 = L.LandingX0 + LandDepth;

		if (P.Shape == EWorldCreationStairShape::LShape)
		{
			L.LandingYMin = -L.HalfW;
			L.LandingYMax = L.HalfW;
		}
		else // UShape
		{
			const float Gap = FMath::Max(P.WellGap, 0.0f);
			L.SecondFlightCenterY = L.TurnSign * (L.Width + Gap);
			if (L.TurnSign > 0.0f)
			{
				L.LandingYMin = -L.HalfW;
				L.LandingYMax = L.SecondFlightCenterY + L.HalfW;
			}
			else
			{
				L.LandingYMin = L.SecondFlightCenterY - L.HalfW;
				L.LandingYMax = L.HalfW;
			}
		}
		return L;
	}
}

AWorldCreationStairActor::AWorldCreationStairActor()
{
	PrimaryActorTick.bCanEverTick = false;

	// BoxComponent 仅用于编辑器选择查询，不阻挡角色移动
	CollisionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("CollisionBox"));
	RootComponent = CollisionBox;
	CollisionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CollisionBox->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Ignore);
	CollisionBox->SetCollisionResponseToChannel(ECC_Visibility, ECollisionResponse::ECR_Block);
	CollisionBox->SetBoxExtent(FVector(50.0f));
	CollisionBox->SetVisibility(false);

	// ProceduralMesh 负责渲染与物理碰撞
	StairMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("StairMesh"));
	StairMesh->SetupAttachment(CollisionBox);
	StairMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	StairMesh->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Block);
	StairMesh->SetCollisionObjectType(ECC_WorldStatic);
	StairMesh->bUseComplexAsSimpleCollision = false;
}

void AWorldCreationStairActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RebuildMesh();
}

void AWorldCreationStairActor::PostLoad()
{
	Super::PostLoad();
	RebuildMesh();
}

void AWorldCreationStairActor::SetCreateCollision(bool bCreate)
{
	bCreatePhysicsCollision = bCreate;
	if (StairMesh)
	{
		StairMesh->SetCollisionEnabled(bCreate ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	if (CollisionBox)
	{
		CollisionBox->SetCollisionEnabled(bCreate ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}
}

void AWorldCreationStairActor::UpdateActorTransformFromParams()
{
	const FVector& S = StairParams.StartPoint;
	const FVector& E = StairParams.EndPoint;
	FVector Dir2D = E - S;
	Dir2D.Z = 0.0f;
	const float RunLength = Dir2D.Size();

	const FVector Center((S.X + E.X) * 0.5f, (S.Y + E.Y) * 0.5f, S.Z);
	SetActorLocation(Center);
	if (RunLength > 0.1f)
	{
		SetActorRotation(FRotationMatrix::MakeFromX(Dir2D / RunLength).Rotator());
	}
}

void AWorldCreationStairActor::SetStairParameters(const FStairParameters& InParams)
{
	StairParams = InParams;
	StairParams.Width = FMath::Max(StairParams.Width, 1.0f);
	StairParams.TotalHeight = FMath::Max(StairParams.TotalHeight, 1.0f);
	StairParams.StepCount = FMath::Max(StairParams.StepCount, 1);
	StairParams.SlabThickness = FMath::Clamp(StairParams.SlabThickness, 6.0f, 60.0f);
	StairParams.FirstFlightStepRatio = FMath::Clamp(StairParams.FirstFlightStepRatio, 0.2f, 0.8f);
	StairParams.LandingDepth = FMath::Clamp(StairParams.LandingDepth, 60.0f, 400.0f);
	StairParams.WellGap = FMath::Clamp(StairParams.WellGap, 0.0f, 300.0f);
	StairParams.InnerRadius = FMath::Clamp(StairParams.InnerRadius, 8.0f, 150.0f);
	StairParams.OuterRadius = FMath::Max(StairParams.OuterRadius, StairParams.InnerRadius + 40.0f);
	StairParams.TotalSweepAngle = FMath::Clamp(StairParams.TotalSweepAngle, 90.0f, 720.0f);

	UpdateActorTransformFromParams();
	RebuildMesh();
}

void AWorldCreationStairActor::SyncParametersFromActorTransform()
{
	FVector OldDir = StairParams.EndPoint - StairParams.StartPoint;
	OldDir.Z = 0.0f;
	const float HalfRun = OldDir.Size() * 0.5f;
	if (HalfRun < 0.5f)
	{
		return;
	}

	const FVector ActorLoc = GetActorLocation();
	FVector Forward = GetActorForwardVector();
	Forward.Z = 0.0f;
	if (!Forward.Normalize())
	{
		Forward = OldDir.GetSafeNormal2D();
	}

	const FVector NewStart = ActorLoc - Forward * HalfRun;
	const FVector NewEnd = ActorLoc + Forward * HalfRun;

	if (!NewStart.Equals(StairParams.StartPoint, 0.01f) || !NewEnd.Equals(StairParams.EndPoint, 0.01f))
	{
		StairParams.StartPoint = NewStart;
		StairParams.EndPoint = NewEnd;
		RebuildMesh();
	}
}

float AWorldCreationStairActor::GetEffectiveWalkLength() const
{
	FVector Dir2D = StairParams.EndPoint - StairParams.StartPoint;
	Dir2D.Z = 0.0f;
	const float RunLength = FMath::Max(Dir2D.Size(), 1.0f);

	switch (StairParams.Shape)
	{
	case EWorldCreationStairShape::Straight:
		return RunLength;
	case EWorldCreationStairShape::LShape:
	case EWorldCreationStairShape::UShape:
	{
		const StairBuilderUtil::FLULayout L = StairBuilderUtil::ComputeLULayout(StairParams, RunLength);
		return L.Flight1Run + L.Flight2Run;
	}
	case EWorldCreationStairShape::Spiral:
	{
		const float MidR = 0.5f * (StairParams.InnerRadius + FMath::Max(StairParams.OuterRadius, StairParams.InnerRadius + 40.0f));
		return MidR * FMath::DegreesToRadians(FMath::Clamp(StairParams.TotalSweepAngle, 90.0f, 720.0f));
	}
	default:
		return RunLength;
	}
}

void AWorldCreationStairActor::GetWorldFootprintPolygon(TArray<FVector>& OutPolygonWorld, float MarginCm) const
{
	OutPolygonWorld.Reset();

	FVector Dir2D = StairParams.EndPoint - StairParams.StartPoint;
	Dir2D.Z = 0.0f;
	const float RunLength = Dir2D.Size();
	if (RunLength < 1.0f) return;

	const FTransform ActorTx = GetActorTransform();
	const float HalfRun = RunLength * 0.5f;
	const float HalfW = StairParams.Width * 0.5f;
	const float M = FMath::Max(MarginCm, 0.0f);

	auto AddLocalPt = [&](float LX, float LY)
	{
		FVector W = ActorTx.TransformPosition(FVector(LX, LY, 0.0f));
		W.Z = StairParams.StartPoint.Z;
		OutPolygonWorld.Add(W);
	};

	if (StairParams.Shape == EWorldCreationStairShape::Straight)
	{
		AddLocalPt(-HalfRun - M, -HalfW - M);
		AddLocalPt( HalfRun + M, -HalfW - M);
		AddLocalPt( HalfRun + M,  HalfW + M);
		AddLocalPt(-HalfRun - M,  HalfW + M);
	}
	else if (StairParams.Shape == EWorldCreationStairShape::LShape)
	{
		const StairBuilderUtil::FLULayout L = StairBuilderUtil::ComputeLULayout(StairParams, RunLength);
		const float XStart = -HalfRun - M;
		const float XLandEnd = L.LandingX1 + M;
		const float F2X0 = L.LandingX1 - L.Width - M;
		if (L.TurnSign > 0.0f)
		{
			// 精确 6 边形 L 形轮廓
			const float YMin = -HalfW - M;
			const float YInner = HalfW + M;
			const float YMax = HalfW + L.Flight2Run + M;
			AddLocalPt(XStart,   YMin);
			AddLocalPt(XLandEnd, YMin);
			AddLocalPt(XLandEnd, YMax);
			AddLocalPt(F2X0,     YMax);
			AddLocalPt(F2X0,     YInner);
			AddLocalPt(XStart,   YInner);
		}
		else
		{
			const float YMax = HalfW + M;
			const float YInner = -HalfW - M;
			const float YMin = -HalfW - L.Flight2Run - M;
			AddLocalPt(XStart,   YInner);
			AddLocalPt(F2X0,     YInner);
			AddLocalPt(F2X0,     YMin);
			AddLocalPt(XLandEnd, YMin);
			AddLocalPt(XLandEnd, YMax);
			AddLocalPt(XStart,   YMax);
		}
	}
	else if (StairParams.Shape == EWorldCreationStairShape::UShape)
	{
		const StairBuilderUtil::FLULayout L = StairBuilderUtil::ComputeLULayout(StairParams, RunLength);
		const float XMin = FMath::Min(-HalfRun, L.LandingX0 - L.Flight2Run) - M;
		const float XMax = L.LandingX1 + M;
		const float YMin = L.LandingYMin - M;
		const float YMax = L.LandingYMax + M;
		AddLocalPt(XMin, YMin);
		AddLocalPt(XMax, YMin);
		AddLocalPt(XMax, YMax);
		AddLocalPt(XMin, YMax);
	}
	else if (StairParams.Shape == EWorldCreationStairShape::Spiral)
	{
		const float OuterR = FMath::Max(StairParams.OuterRadius, StairParams.InnerRadius + 40.0f) + M;
		const int32 Sides = 16;
		for (int32 i = 0; i < Sides; ++i)
		{
			const float Angle = (2.0f * PI * static_cast<float>(i)) / static_cast<float>(Sides);
			AddLocalPt(-HalfRun + OuterR * FMath::Cos(Angle), OuterR * FMath::Sin(Angle));
		}
	}
}

void AWorldCreationStairActor::GetWorldRailingSegments(TArray<TPair<FVector, FVector>>& OutSegments) const
{
	OutSegments.Reset();

	FVector Dir2D = StairParams.EndPoint - StairParams.StartPoint;
	Dir2D.Z = 0.0f;
	const float RunLength = Dir2D.Size();
	if (RunLength < 1.0f) return;

	const FTransform ActorTx = GetActorTransform();
	const float HalfRun = RunLength * 0.5f;
	const float HalfW = StairParams.Width * 0.5f;
	const float Inset = FMath::Max(1.0f, HalfW - 4.0f);
	const float TotalH = FMath::Max(StairParams.TotalHeight, 1.0f);

	auto AddSeg = [&](const FVector& LocalA, const FVector& LocalB)
	{
		if (FVector::Dist2D(LocalA, LocalB) > 8.0f)
		{
			OutSegments.Emplace(ActorTx.TransformPosition(LocalA), ActorTx.TransformPosition(LocalB));
		}
	};

	if (StairParams.Shape == EWorldCreationStairShape::Straight)
	{
		AddSeg(FVector(-HalfRun, -Inset, 0.0f), FVector(HalfRun, -Inset, TotalH));
		AddSeg(FVector(-HalfRun,  Inset, 0.0f), FVector(HalfRun,  Inset, TotalH));
	}
	else if (StairParams.Shape == EWorldCreationStairShape::LShape)
	{
		const StairBuilderUtil::FLULayout L = StairBuilderUtil::ComputeLULayout(StairParams, RunLength);
		const float OutY = -L.TurnSign * Inset;
		const float InY = L.TurnSign * Inset;
		const float LandBackX = L.LandingX1 - 4.0f;
		const float F2InnerX = L.LandingX1 - L.Width + 4.0f;
		const float F2EndY = L.TurnSign * (HalfW + L.Flight2Run);

		// 外侧连续护栏：第一跑外侧 -> 平台外角 -> 第二跑外侧
		AddSeg(FVector(-HalfRun, OutY, 0.0f), FVector(L.LandingX0, OutY, L.LandingZ));
		AddSeg(FVector(L.LandingX0, OutY, L.LandingZ), FVector(LandBackX, OutY, L.LandingZ));
		AddSeg(FVector(LandBackX, OutY, L.LandingZ), FVector(LandBackX, InY, L.LandingZ));
		AddSeg(FVector(LandBackX, InY, L.LandingZ), FVector(LandBackX, F2EndY, TotalH));

		// 内侧护栏：第一跑内侧 + 第二跑内侧
		AddSeg(FVector(-HalfRun, InY, 0.0f), FVector(L.LandingX0, InY, L.LandingZ));
		AddSeg(FVector(F2InnerX, InY, L.LandingZ), FVector(F2InnerX, F2EndY, TotalH));
	}
	else if (StairParams.Shape == EWorldCreationStairShape::UShape)
	{
		const StairBuilderUtil::FLULayout L = StairBuilderUtil::ComputeLULayout(StairParams, RunLength);
		const float LandBackX = L.LandingX1 - 4.0f;
		const float F1OuterY = -L.TurnSign * Inset;
		const float F1InnerY =  L.TurnSign * Inset;
		const float F2InnerY = L.SecondFlightCenterY - L.TurnSign * Inset;
		const float F2OuterY = L.SecondFlightCenterY + L.TurnSign * Inset;
		const float F2EndX = L.LandingX0 - L.Flight2Run;

		// 第一跑外侧 -> 平台侧 -> 平台背 -> 第二跑外侧
		AddSeg(FVector(-HalfRun, F1OuterY, 0.0f), FVector(L.LandingX0, F1OuterY, L.LandingZ));
		AddSeg(FVector(L.LandingX0, F1OuterY, L.LandingZ), FVector(LandBackX, F1OuterY, L.LandingZ));
		AddSeg(FVector(LandBackX, F1OuterY, L.LandingZ), FVector(LandBackX, F2OuterY, L.LandingZ));
		AddSeg(FVector(LandBackX, F2OuterY, L.LandingZ), FVector(L.LandingX0, F2OuterY, L.LandingZ));
		AddSeg(FVector(L.LandingX0, F2OuterY, L.LandingZ), FVector(F2EndX, F2OuterY, TotalH));

		// 梯井内侧：第一跑内侧 + 梯井连段 + 第二跑内侧
		AddSeg(FVector(-HalfRun, F1InnerY, 0.0f), FVector(L.LandingX0, F1InnerY, L.LandingZ));
		if (FMath::Abs(F2InnerY - F1InnerY) > 10.0f)
		{
			AddSeg(FVector(L.LandingX0, F1InnerY, L.LandingZ), FVector(L.LandingX0, F2InnerY, L.LandingZ));
		}
		AddSeg(FVector(L.LandingX0, F2InnerY, L.LandingZ), FVector(F2EndX, F2InnerY, TotalH));
	}
	else if (StairParams.Shape == EWorldCreationStairShape::Spiral)
	{
		const int32 N = FMath::Max(StairParams.StepCount, 4);
		const float RailR = FMath::Max(StairParams.OuterRadius - 4.0f, StairParams.InnerRadius + 20.0f);
		const float SweepRad = FMath::DegreesToRadians(FMath::Clamp(StairParams.TotalSweepAngle, 90.0f, 720.0f));
		const float DirSign = StairParams.bClockwise ? -1.0f : 1.0f;
		// 合并为适度数量的弧段避免过多零碎 Actor
		const int32 Segs = FMath::Clamp(N / 2, 6, 16);
		for (int32 i = 0; i < Segs; ++i)
		{
			const float T0 = static_cast<float>(i) / static_cast<float>(Segs);
			const float T1 = static_cast<float>(i + 1) / static_cast<float>(Segs);
			const float A0 = DirSign * SweepRad * T0;
			const float A1 = DirSign * SweepRad * T1;
			const FVector P0(-HalfRun + RailR * FMath::Cos(A0), RailR * FMath::Sin(A0), TotalH * T0);
			const FVector P1(-HalfRun + RailR * FMath::Cos(A1), RailR * FMath::Sin(A1), TotalH * T1);
			AddSeg(P0, P1);
		}
	}
}

void AWorldCreationStairActor::RebuildMesh()
{
	if (!StairMesh)
	{
		return;
	}

	FVector Dir2D = StairParams.EndPoint - StairParams.StartPoint;
	Dir2D.Z = 0.0f;
	const float RunLength = Dir2D.Size();
	if (RunLength < 1.0f)
	{
		StairMesh->ClearAllMeshSections();
		StairMesh->ClearCollisionConvexMeshes();
		return;
	}

	const float HalfRun = RunLength * 0.5f;
	const float Width = FMath::Max(StairParams.Width, 1.0f);
	const float HalfW = Width * 0.5f;
	const float TotalH = FMath::Max(StairParams.TotalHeight, 1.0f);
	const int32 N = FMath::Max(StairParams.StepCount, 1);

	FWorldCreationMeshBuilder Builder;
	TArray<TArray<FVector>> ConvexHulls;
	FBox LocalBounds(ForceInit);

	if (StairParams.Shape == EWorldCreationStairShape::Straight)
	{
		StairBuilderUtil::BuildFlight(
			Builder, ConvexHulls,
			FVector(-HalfRun, 0.0f, 0.0f),
			FVector(1.0f, 0.0f, 0.0f),
			FVector(0.0f, 1.0f, 0.0f),
			RunLength, Width, 0.0f, TotalH, N,
			StairParams.Style, StairParams.SlabThickness,
			StairParams.bUseRampSimpleCollision, LocalBounds);
	}
	else if (StairParams.Shape == EWorldCreationStairShape::LShape)
	{
		const StairBuilderUtil::FLULayout L = StairBuilderUtil::ComputeLULayout(StairParams, RunLength);
		// 第一跑 (+X)
		StairBuilderUtil::BuildFlight(
			Builder, ConvexHulls,
			FVector(-HalfRun, 0.0f, 0.0f),
			FVector(1.0f, 0.0f, 0.0f),
			FVector(0.0f, 1.0f, 0.0f),
			L.Flight1Run, L.Width, 0.0f, L.LandingZ, L.N1,
			StairParams.Style, StairParams.SlabThickness,
			StairParams.bUseRampSimpleCollision, LocalBounds);

		// 转角休息平台
		StairBuilderUtil::BuildLandingBox(
			Builder, ConvexHulls,
			L.LandingX0, L.LandingX1,
			L.LandingYMin, L.LandingYMax,
			L.LandingZ, StairParams.Style, StairParams.SlabThickness, LocalBounds);

		// 第二跑（沿 TurnSign * Y 方向 90° 转弯）
		const FVector F2Forward(0.0f, L.TurnSign, 0.0f);
		const FVector F2Right = FVector::CrossProduct(FVector::UpVector, F2Forward).GetSafeNormal();
		const FVector F2Origin(L.LandingX1 - L.HalfW, L.TurnSign * L.HalfW, 0.0f);
		StairBuilderUtil::BuildFlight(
			Builder, ConvexHulls,
			F2Origin, F2Forward, F2Right,
			L.Flight2Run, L.Width, L.LandingZ, TotalH, L.N2,
			StairParams.Style, StairParams.SlabThickness,
			StairParams.bUseRampSimpleCollision, LocalBounds);
	}
	else if (StairParams.Shape == EWorldCreationStairShape::UShape)
	{
		const StairBuilderUtil::FLULayout L = StairBuilderUtil::ComputeLULayout(StairParams, RunLength);
		// 第一跑 (+X)
		StairBuilderUtil::BuildFlight(
			Builder, ConvexHulls,
			FVector(-HalfRun, 0.0f, 0.0f),
			FVector(1.0f, 0.0f, 0.0f),
			FVector(0.0f, 1.0f, 0.0f),
			L.Flight1Run, L.Width, 0.0f, L.LandingZ, L.N1,
			StairParams.Style, StairParams.SlabThickness,
			StairParams.bUseRampSimpleCollision, LocalBounds);

		// 跨两跑+梯井的大休息平台
		StairBuilderUtil::BuildLandingBox(
			Builder, ConvexHulls,
			L.LandingX0, L.LandingX1,
			L.LandingYMin, L.LandingYMax,
			L.LandingZ, StairParams.Style, StairParams.SlabThickness, LocalBounds);

		// 第二跑（沿 -X 折返）
		const FVector F2Origin(L.LandingX0, L.SecondFlightCenterY, 0.0f);
		StairBuilderUtil::BuildFlight(
			Builder, ConvexHulls,
			F2Origin, FVector(-1.0f, 0.0f, 0.0f), FVector(0.0f, -1.0f, 0.0f),
			L.Flight2Run, L.Width, L.LandingZ, TotalH, L.N2,
			StairParams.Style, StairParams.SlabThickness,
			StairParams.bUseRampSimpleCollision, LocalBounds);
	}
	else if (StairParams.Shape == EWorldCreationStairShape::Spiral)
	{
		const float UVScale = FWorldCreationMeshBuilder::DefaultUVScale;
		const float InnerR = FMath::Clamp(StairParams.InnerRadius, 8.0f, 150.0f);
		const float OuterR = FMath::Max(StairParams.OuterRadius, InnerR + 40.0f);
		const float SweepRad = FMath::DegreesToRadians(FMath::Clamp(StairParams.TotalSweepAngle, 90.0f, 720.0f));
		const float DirSign = StairParams.bClockwise ? -1.0f : 1.0f;
		const float StepH = TotalH / static_cast<float>(N);
		const float DTheta = (DirSign * SweepRad) / static_cast<float>(N);
		const bool bOpen = (StairParams.Style == EWorldCreationStairStyle::OpenSlab);
		const float SlabT = FMath::Max(StairParams.SlabThickness, 6.0f);
		const FVector CenterPt(-HalfRun, 0.0f, 0.0f);

		// 1. 中柱（16 边圆柱）
		const int32 ColSides = 16;
		const float ColH = TotalH + 10.0f;
		TArray<FVector> ColHull;
		ColHull.Reserve(ColSides * 2);
		for (int32 s = 0; s < ColSides; ++s)
		{
			const float A0 = (2.0f * PI * static_cast<float>(s)) / static_cast<float>(ColSides);
			const float A1 = (2.0f * PI * static_cast<float>(s + 1)) / static_cast<float>(ColSides);
			const FVector B0 = CenterPt + FVector(InnerR * FMath::Cos(A0), InnerR * FMath::Sin(A0), 0.0f);
			const FVector B1 = CenterPt + FVector(InnerR * FMath::Cos(A1), InnerR * FMath::Sin(A1), 0.0f);
			const FVector T0(B0.X, B0.Y, ColH);
			const FVector T1(B1.X, B1.Y, ColH);
			const FVector MidNorm(FMath::Cos(0.5f * (A0 + A1)), FMath::Sin(0.5f * (A0 + A1)), 0.0f);

			Builder.AddQuadAutoUV(B0, B1, T1, T0, MidNorm, UVScale);
			Builder.AddTriangle(
				CenterPt + FVector(0, 0, ColH), T0, T1, FVector::UpVector,
				FVector2D(0, 0), FVector2D(T0.X * UVScale, T0.Y * UVScale), FVector2D(T1.X * UVScale, T1.Y * UVScale));
			Builder.AddTriangle(
				CenterPt, B1, B0, FVector::DownVector,
				FVector2D(0, 0), FVector2D(B1.X * UVScale, B1.Y * UVScale), FVector2D(B0.X * UVScale, B0.Y * UVScale));
			ColHull.Add(B0);
			ColHull.Add(T0);
			LocalBounds += B0;
			LocalBounds += T0;
		}
		ConvexHulls.Add(MoveTemp(ColHull));

		// 2. 螺旋扇形踏步
		for (int32 i = 0; i < N; ++i)
		{
			const float A0 = static_cast<float>(i) * DTheta;
			const float A1 = static_cast<float>(i + 1) * DTheta;
			const float Z0 = static_cast<float>(i) * StepH;
			const float Z1 = static_cast<float>(i + 1) * StepH;
			const float ZBot = bOpen ? FMath::Max(0.0f, Z0 - SlabT) : 0.0f;

			const FVector Dir0(FMath::Cos(A0), FMath::Sin(A0), 0.0f);
			const FVector Dir1(FMath::Cos(A1), FMath::Sin(A1), 0.0f);

			const FVector InB0 = CenterPt + Dir0 * InnerR + FVector(0, 0, ZBot);
			const FVector OutB0 = CenterPt + Dir0 * OuterR + FVector(0, 0, ZBot);
			const FVector OutB1 = CenterPt + Dir1 * OuterR + FVector(0, 0, ZBot);
			const FVector InB1 = CenterPt + Dir1 * InnerR + FVector(0, 0, ZBot);

			const FVector InT0(InB0.X, InB0.Y, Z1);
			const FVector OutT0(OutB0.X, OutB0.Y, Z1);
			const FVector OutT1(OutB1.X, OutB1.Y, Z1);
			const FVector InT1(InB1.X, InB1.Y, Z1);

			LocalBounds += OutB0;
			LocalBounds += OutT1;

			// 顶面与底面
			Builder.AddQuadAutoUV(InT0, OutT0, OutT1, InT1, FVector::UpVector, UVScale);
			Builder.AddQuadAutoUV(InB1, OutB1, OutB0, InB0, FVector::DownVector, UVScale);

			// 外弧立面
			const FVector OutNorm = (Dir0 + Dir1).GetSafeNormal();
			Builder.AddQuadAutoUV(OutB0, OutB1, OutT1, OutT0, OutNorm, UVScale);

			// 前踢面与后立面
			const FVector FrontNorm = FVector(-Dir0.Y, Dir0.X, 0.0f) * (-DirSign);
			const FVector BackNorm = FVector(-Dir1.Y, Dir1.X, 0.0f) * (DirSign);
			Builder.AddQuadAutoUV(InB0, OutB0, OutT0, InT0, FrontNorm, UVScale);
			Builder.AddQuadAutoUV(OutB1, InB1, InT1, OutT1, BackNorm, UVScale);

			// 凸包（平滑斜坡楔体 vs 阶梯块）
			if (StairParams.bUseRampSimpleCollision)
			{
				const FVector InR0(InB0.X, InB0.Y, Z0);
				const FVector OutR0(OutB0.X, OutB0.Y, Z0);
				TArray<FVector> WedgeHull = { InB0, OutB0, OutB1, InB1, InR0, OutR0, OutT1, InT1 };
				ConvexHulls.Add(MoveTemp(WedgeHull));
			}
			else
			{
				TArray<FVector> StepHull = { InB0, OutB0, OutB1, InB1, InT0, OutT0, OutT1, InT1 };
				ConvexHulls.Add(MoveTemp(StepHull));
			}
		}
	}

	Builder.ApplyToComponent(StairMesh, bCreatePhysicsCollision);

	StairMesh->ClearCollisionConvexMeshes();
	if (bCreatePhysicsCollision)
	{
		StairMesh->bUseComplexAsSimpleCollision = false;
		for (const TArray<FVector>& Hull : ConvexHulls)
		{
			StairMesh->AddCollisionConvexMesh(Hull);
		}
		StairMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		StairMesh->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Block);
	}
	else
	{
		StairMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	UMaterialInterface* MatToUse = StairParams.StairMaterial.Get();
	if (!MatToUse)
	{
		MatToUse = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
	}
	StairMesh->SetMaterial(0, MatToUse);

	if (!LocalBounds.IsValid)
	{
		LocalBounds = FBox(FVector(-HalfRun, -HalfW, 0.0f), FVector(HalfRun, HalfW, TotalH));
	}
	UpdateCollisionBox(LocalBounds);
}

void AWorldCreationStairActor::UpdateCollisionBox(const FBox& LocalBounds)
{
	if (!CollisionBox)
	{
		return;
	}
	const FVector Extent = LocalBounds.GetExtent().ComponentMax(FVector(10.0f));
	CollisionBox->SetBoxExtent(Extent);
}

#if WITH_EDITOR
void AWorldCreationStairActor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	UpdateActorTransformFromParams();
	RebuildMesh();
}

void AWorldCreationStairActor::PostEditMove(bool bFinished)
{
	Super::PostEditMove(bFinished);
	SyncParametersFromActorTransform();
}

void AWorldCreationStairActor::PostEditUndo()
{
	Super::PostEditUndo();
	UpdateActorTransformFromParams();
	RebuildMesh();
}
#endif
