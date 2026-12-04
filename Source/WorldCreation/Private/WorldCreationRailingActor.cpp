// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationRailingActor.h"
#include "WorldCreationMeshBuilder.h"
#include "ProceduralMeshComponent.h"
#include "Materials/Material.h"
#include "MaterialDomain.h"

AWorldCreationRailingActor::AWorldCreationRailingActor()
{
	PrimaryActorTick.bCanEverTick = false;

	RailingMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("RailingMesh"));
	RootComponent = RailingMesh;
	RailingMesh->SetMobility(EComponentMobility::Movable);
	RailingMesh->bUseComplexAsSimpleCollision = false;
}

void AWorldCreationRailingActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RebuildMesh();
}

void AWorldCreationRailingActor::PostLoad()
{
	Super::PostLoad();
	RebuildMesh();
}

void AWorldCreationRailingActor::SetCreateCollision(bool bCreate)
{
	if (bCreatePhysicsCollision != bCreate)
	{
		bCreatePhysicsCollision = bCreate;
		RebuildMesh();
	}
}

float AWorldCreationRailingActor::GetRailingLength() const
{
	return FVector::Dist2D(RailingParams.StartPoint, RailingParams.EndPoint);
}

void AWorldCreationRailingActor::UpdateActorTransformFromParams()
{
	const FVector Delta2D(
		RailingParams.EndPoint.X - RailingParams.StartPoint.X,
		RailingParams.EndPoint.Y - RailingParams.StartPoint.Y,
		0.0f);

	const float StartWorldZ = RailingParams.StartPoint.Z + RailingParams.StartZOffset;
	const float EndWorldZ = RailingParams.EndPoint.Z + RailingParams.EndZOffset;
	const float BaseZ = FMath::Min(StartWorldZ, EndWorldZ);

	const FVector Mid(
		(RailingParams.StartPoint.X + RailingParams.EndPoint.X) * 0.5f,
		(RailingParams.StartPoint.Y + RailingParams.EndPoint.Y) * 0.5f,
		BaseZ);

	FRotator Rot = FRotator::ZeroRotator;
	if (!Delta2D.IsNearlyZero(0.01f))
	{
		Rot.Yaw = FMath::RadiansToDegrees(FMath::Atan2(Delta2D.Y, Delta2D.X));
	}

	SetActorLocationAndRotation(Mid, Rot);
}

void AWorldCreationRailingActor::SetRailingParameters(const FRailingParameters& InParams)
{
	RailingParams = InParams;
	RailingParams.RailingHeight = FMath::Max(RailingParams.RailingHeight, 20.0f);
	RailingParams.HandrailWidth = FMath::Max(RailingParams.HandrailWidth, 1.0f);
	RailingParams.HandrailThickness = FMath::Max(RailingParams.HandrailThickness, 1.0f);
	RailingParams.PostSpacing = FMath::Max(RailingParams.PostSpacing, 20.0f);
	RailingParams.PostSize = FMath::Max(RailingParams.PostSize, 1.0f);

	UpdateActorTransformFromParams();
	RebuildMesh();
}

void AWorldCreationRailingActor::SyncParametersFromActorTransform()
{
	const float Length = GetRailingLength();
	if (Length < 0.1f)
	{
		return;
	}

	const float OldStartWorldZ = RailingParams.StartPoint.Z + RailingParams.StartZOffset;
	const float OldEndWorldZ = RailingParams.EndPoint.Z + RailingParams.EndZOffset;
	const float OldBaseZ = FMath::Min(OldStartWorldZ, OldEndWorldZ);
	const float LocalStartZ = OldStartWorldZ - OldBaseZ;
	const float LocalEndZ = OldEndWorldZ - OldBaseZ;

	const FVector Loc = GetActorLocation();
	FVector Dir = GetActorForwardVector();
	Dir.Z = 0.0f;
	if (!Dir.Normalize())
	{
		Dir = FVector::ForwardVector;
	}

	const float HalfLen = Length * 0.5f;
	const FVector NewStart(Loc.X - Dir.X * HalfLen, Loc.Y - Dir.Y * HalfLen, Loc.Z + LocalStartZ - RailingParams.StartZOffset);
	const FVector NewEnd(Loc.X + Dir.X * HalfLen, Loc.Y + Dir.Y * HalfLen, Loc.Z + LocalEndZ - RailingParams.EndZOffset);

	RailingParams.StartPoint = NewStart;
	RailingParams.EndPoint = NewEnd;
}

void AWorldCreationRailingActor::RebuildMesh()
{
	if (!RailingMesh)
	{
		return;
	}

	const float Length = GetRailingLength();
	if (Length < 1.0f)
	{
		RailingMesh->ClearAllMeshSections();
		RailingMesh->ClearCollisionConvexMeshes();
		return;
	}

	const float HalfLen = Length * 0.5f;
	const float StartWorldZ = RailingParams.StartPoint.Z + RailingParams.StartZOffset;
	const float EndWorldZ = RailingParams.EndPoint.Z + RailingParams.EndZOffset;
	const float BaseZ = FMath::Min(StartWorldZ, EndWorldZ);
	const float ZS = StartWorldZ - BaseZ;
	const float ZE = EndWorldZ - BaseZ;

	const float H = FMath::Max(RailingParams.RailingHeight, 20.0f);
	const float RailHalfW = FMath::Max(RailingParams.HandrailWidth, 1.0f) * 0.5f;
	const float RailHalfT = FMath::Max(RailingParams.HandrailThickness, 1.0f) * 0.5f;
	const float PostHalf = FMath::Max(RailingParams.PostSize, 1.0f) * 0.5f;
	const float UVScale = FWorldCreationMeshBuilder::DefaultUVScale;

	FWorldCreationMeshBuilder Builder;

	auto EmitSlopedBar = [&](float X0, float Z0, float X1, float Z1, float HalfW, float HalfT)
	{
		const FVector B0(X0, -HalfW, Z0 - HalfT);
		const FVector B1(X1, -HalfW, Z1 - HalfT);
		const FVector B2(X1,  HalfW, Z1 - HalfT);
		const FVector B3(X0,  HalfW, Z0 - HalfT);

		const FVector T0(X0, -HalfW, Z0 + HalfT);
		const FVector T1(X1, -HalfW, Z1 + HalfT);
		const FVector T2(X1,  HalfW, Z1 + HalfT);
		const FVector T3(X0,  HalfW, Z0 + HalfT);

		const FVector TopNormal = FVector(-(Z1 - Z0), 0.0f, X1 - X0).GetSafeNormal();
		const FVector BotNormal = -TopNormal;

		Builder.AddQuadAutoUV(B0, B1, T1, T0, FVector( 0.0f, -1.0f, 0.0f), UVScale);
		Builder.AddQuadAutoUV(B2, B3, T3, T2, FVector( 0.0f,  1.0f, 0.0f), UVScale);
		Builder.AddQuadAutoUV(T0, T1, T2, T3, TopNormal, UVScale);
		Builder.AddQuadAutoUV(B3, B2, B1, B0, BotNormal, UVScale);
		Builder.AddQuadAutoUV(B3, B0, T0, T3, FVector(-1.0f,  0.0f, 0.0f), UVScale);
		Builder.AddQuadAutoUV(B1, B2, T2, T1, FVector( 1.0f,  0.0f, 0.0f), UVScale);
	};

	auto EmitVerticalPost = [&](float CenterX, float ZBot, float ZTop, float HalfSize)
	{
		if (ZTop - ZBot < 1.0f) return;
		const float X0 = CenterX - HalfSize;
		const float X1 = CenterX + HalfSize;

		const FVector B0(X0, -HalfSize, ZBot);
		const FVector B1(X1, -HalfSize, ZBot);
		const FVector B2(X1,  HalfSize, ZBot);
		const FVector B3(X0,  HalfSize, ZBot);

		const FVector T0(X0, -HalfSize, ZTop);
		const FVector T1(X1, -HalfSize, ZTop);
		const FVector T2(X1,  HalfSize, ZTop);
		const FVector T3(X0,  HalfSize, ZTop);

		Builder.AddQuadAutoUV(B0, B1, T1, T0, FVector( 0.0f, -1.0f,  0.0f), UVScale);
		Builder.AddQuadAutoUV(B1, B2, T2, T1, FVector( 1.0f,  0.0f,  0.0f), UVScale);
		Builder.AddQuadAutoUV(B2, B3, T3, T2, FVector( 0.0f,  1.0f,  0.0f), UVScale);
		Builder.AddQuadAutoUV(B3, B0, T0, T3, FVector(-1.0f,  0.0f,  0.0f), UVScale);
		Builder.AddQuadAutoUV(T0, T1, T2, T3, FVector( 0.0f,  0.0f,  1.0f), UVScale);
		Builder.AddQuadAutoUV(B3, B2, B1, B0, FVector( 0.0f,  0.0f, -1.0f), UVScale);
	};

	// 1. 顶部扶手
	EmitSlopedBar(-HalfLen, ZS + H - RailHalfT, HalfLen, ZE + H - RailHalfT, RailHalfW, RailHalfT);

	// 2. 中横杆（可选）
	if (RailingParams.bIncludeMiddleRail && H > 40.0f)
	{
		EmitSlopedBar(-HalfLen, ZS + H * 0.5f, HalfLen, ZE + H * 0.5f, RailHalfW * 0.6f, RailHalfT * 0.6f);
	}

	// 3. 下横杆（可选）
	if (RailingParams.bIncludeBottomRail && H > 35.0f)
	{
		EmitSlopedBar(-HalfLen, ZS + 14.0f, HalfLen, ZE + 14.0f, RailHalfW * 0.6f, RailHalfT * 0.6f);
	}

	// 4. 均匀分布垂直立柱（两端始终保留立柱）
	const float UsableSpan = FMath::Max(0.0f, Length - PostHalf * 2.0f);
	if (UsableSpan < 1.0f)
	{
		const float MidZ = (ZS + ZE) * 0.5f;
		EmitVerticalPost(0.0f, MidZ, MidZ + H - RailHalfT * 2.0f, PostHalf);
	}
	else
	{
		const int32 NumSpans = FMath::Max(1, FMath::CeilToInt(Length / FMath::Max(RailingParams.PostSpacing, 20.0f)));
		for (int32 k = 0; k <= NumSpans; ++k)
		{
			const float T = static_cast<float>(k) / static_cast<float>(NumSpans);
			const float Px = FMath::Lerp(-HalfLen + PostHalf, HalfLen - PostHalf, T);
			const float BaseAtX = FMath::Lerp(ZS, ZE, T);
			const float TopAtX = BaseAtX + H - RailHalfT * 2.0f;
			EmitVerticalPost(Px, BaseAtX, TopAtX, PostHalf);
		}
	}

	Builder.ApplyToComponent(RailingMesh, bCreatePhysicsCollision, 0);

	// 单个包络斜向凸包碰撞体，防止角色穿过或坠落
	RailingMesh->ClearCollisionConvexMeshes();
	if (bCreatePhysicsCollision)
	{
		const float CollHalfW = FMath::Max(RailHalfW, PostHalf);
		TArray<FVector> Hull;
		Hull.Reserve(8);
		Hull.Add(FVector(-HalfLen, -CollHalfW, ZS));
		Hull.Add(FVector( HalfLen, -CollHalfW, ZE));
		Hull.Add(FVector( HalfLen,  CollHalfW, ZE));
		Hull.Add(FVector(-HalfLen,  CollHalfW, ZS));
		Hull.Add(FVector(-HalfLen, -CollHalfW, ZS + H));
		Hull.Add(FVector( HalfLen, -CollHalfW, ZE + H));
		Hull.Add(FVector( HalfLen,  CollHalfW, ZE + H));
		Hull.Add(FVector(-HalfLen,  CollHalfW, ZS + H));

		RailingMesh->bUseComplexAsSimpleCollision = false;
		RailingMesh->AddCollisionConvexMesh(Hull);
		RailingMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		RailingMesh->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Block);
	}
	else
	{
		RailingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	UMaterialInterface* MatToUse = RailingParams.RailingMaterial.Get();
	if (!MatToUse)
	{
		MatToUse = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
	}
	RailingMesh->SetMaterial(0, MatToUse);
}

#if WITH_EDITOR
void AWorldCreationRailingActor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	UpdateActorTransformFromParams();
	RebuildMesh();
}

void AWorldCreationRailingActor::PostEditMove(bool bFinished)
{
	Super::PostEditMove(bFinished);
	SyncParametersFromActorTransform();
}

void AWorldCreationRailingActor::PostEditUndo()
{
	Super::PostEditUndo();
	UpdateActorTransformFromParams();
	RebuildMesh();
}
#endif
