// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationRampActor.h"
#include "WorldCreationMeshBuilder.h"
#include "ProceduralMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Materials/Material.h"
#include "MaterialDomain.h"

AWorldCreationRampActor::AWorldCreationRampActor()
{
	PrimaryActorTick.bCanEverTick = false;

	CollisionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("CollisionBox"));
	RootComponent = CollisionBox;
	CollisionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CollisionBox->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Ignore);
	CollisionBox->SetCollisionResponseToChannel(ECC_Visibility, ECollisionResponse::ECR_Block);
	CollisionBox->SetBoxExtent(FVector(50.0f));
	CollisionBox->SetVisibility(false);

	RampMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("RampMesh"));
	RampMesh->SetupAttachment(CollisionBox);
	RampMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	RampMesh->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Block);
	RampMesh->SetCollisionObjectType(ECC_WorldStatic);
	RampMesh->bUseComplexAsSimpleCollision = false;
}

void AWorldCreationRampActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RebuildMesh();
}

void AWorldCreationRampActor::PostLoad()
{
	Super::PostLoad();
	RebuildMesh();
}

void AWorldCreationRampActor::SetCreateCollision(bool bCreate)
{
	bCreatePhysicsCollision = bCreate;
	if (RampMesh)
	{
		RampMesh->SetCollisionEnabled(bCreate ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	if (CollisionBox)
	{
		CollisionBox->SetCollisionEnabled(bCreate ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}
}

void AWorldCreationRampActor::UpdateActorTransformFromParams()
{
	const FVector& S = RampParams.StartPoint;
	const FVector& E = RampParams.EndPoint;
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

void AWorldCreationRampActor::SetRampParameters(const FRampParameters& InParams)
{
	RampParams = InParams;
	RampParams.Width = FMath::Max(RampParams.Width, 1.0f);

	UpdateActorTransformFromParams();
	RebuildMesh();
}

void AWorldCreationRampActor::SyncParametersFromActorTransform()
{
	FVector OldDir = RampParams.EndPoint - RampParams.StartPoint;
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

	if (!NewStart.Equals(RampParams.StartPoint, 0.01f) || !NewEnd.Equals(RampParams.EndPoint, 0.01f))
	{
		RampParams.StartPoint = NewStart;
		RampParams.EndPoint = NewEnd;
		RebuildMesh();
	}
}

void AWorldCreationRampActor::RebuildMesh()
{
	if (!RampMesh)
	{
		return;
	}

	FVector Dir2D = RampParams.EndPoint - RampParams.StartPoint;
	Dir2D.Z = 0.0f;
	const float RunLength = Dir2D.Size();
	if (RunLength < 1.0f)
	{
		RampMesh->ClearAllMeshSections();
		RampMesh->ClearCollisionConvexMeshes();
		return;
	}

	const float HalfRun = RunLength * 0.5f;
	const float Width = FMath::Max(RampParams.Width, 1.0f);
	const float HalfW = Width * 0.5f;
	const float ZS = RampParams.StartHeight;
	const float ZE = RampParams.EndHeight;
	float ZBot = FMath::Min(ZS, ZE);
	if (FMath::IsNearlyEqual(ZS, ZE, 0.1f))
	{
		ZBot = ZS - 10.0f; // 防止起止高度相同时退化为零厚度薄片
	}

	const float UVScale = FWorldCreationMeshBuilder::DefaultUVScale;
	const float SlopeLen = FVector2D(RunLength, ZE - ZS).Size();

	FWorldCreationMeshBuilder Builder;

	// 1. 顶面（斜面，按实际斜长计算 UV 防止拉伸）
	const FVector SlopeDir = FVector(RunLength, 0.0f, ZE - ZS).GetSafeNormal();
	FVector TopNormal = FVector::CrossProduct(FVector(0, 1, 0), SlopeDir).GetSafeNormal();
	if (TopNormal.Z < 0.0f)
	{
		TopNormal = -TopNormal;
	}
	Builder.AddQuad(
		FVector(-HalfRun, -HalfW, ZS), FVector(-HalfRun, HalfW, ZS),
		FVector( HalfRun,  HalfW, ZE), FVector( HalfRun, -HalfW, ZE),
		TopNormal,
		FVector2D(0.0f, 0.0f),
		FVector2D(0.0f, Width * UVScale),
		FVector2D(SlopeLen * UVScale, Width * UVScale),
		FVector2D(SlopeLen * UVScale, 0.0f));

	// 2. 底面（Z = ZBot，法线 -Z）
	Builder.AddQuad(
		FVector(-HalfRun, -HalfW, ZBot), FVector(HalfRun, -HalfW, ZBot),
		FVector( HalfRun,  HalfW, ZBot), FVector(-HalfRun, HalfW, ZBot),
		FVector::DownVector,
		FVector2D(0.0f, 0.0f),
		FVector2D(RunLength * UVScale, 0.0f),
		FVector2D(RunLength * UVScale, Width * UVScale),
		FVector2D(0.0f, Width * UVScale));

	// 3. 左侧面（Y = -HalfW，法线 -Y）
	Builder.AddQuad(
		FVector(-HalfRun, -HalfW, ZBot), FVector(HalfRun, -HalfW, ZBot),
		FVector( HalfRun, -HalfW, ZE),   FVector(-HalfRun, -HalfW, ZS),
		FVector(0, -1, 0),
		FVector2D(0.0f, ZBot * UVScale),
		FVector2D(RunLength * UVScale, ZBot * UVScale),
		FVector2D(RunLength * UVScale, ZE * UVScale),
		FVector2D(0.0f, ZS * UVScale));

	// 4. 右侧面（Y = +HalfW，法线 +Y）
	Builder.AddQuad(
		FVector(-HalfRun, HalfW, ZBot), FVector(HalfRun, HalfW, ZBot),
		FVector( HalfRun, HalfW, ZE),   FVector(-HalfRun, HalfW, ZS),
		FVector(0, 1, 0),
		FVector2D(0.0f, ZBot * UVScale),
		FVector2D(RunLength * UVScale, ZBot * UVScale),
		FVector2D(RunLength * UVScale, ZE * UVScale),
		FVector2D(0.0f, ZS * UVScale));

	// 5. 终点立面（X = +HalfRun，法线 +X，跳过零高度退化面）
	if (ZE - ZBot > 0.1f)
	{
		Builder.AddQuad(
			FVector(HalfRun, -HalfW, ZBot), FVector(HalfRun, HalfW, ZBot),
			FVector(HalfRun,  HalfW, ZE),   FVector(HalfRun, -HalfW, ZE),
			FVector(1, 0, 0),
			FVector2D(0.0f, ZBot * UVScale),
			FVector2D(Width * UVScale, ZBot * UVScale),
			FVector2D(Width * UVScale, ZE * UVScale),
			FVector2D(0.0f, ZE * UVScale));
	}

	// 6. 起点立面（X = -HalfRun，法线 -X，跳过零高度退化面）
	if (ZS - ZBot > 0.1f)
	{
		Builder.AddQuad(
			FVector(-HalfRun, -HalfW, ZBot), FVector(-HalfRun, HalfW, ZBot),
			FVector(-HalfRun,  HalfW, ZS),   FVector(-HalfRun, -HalfW, ZS),
			FVector(-1, 0, 0),
			FVector2D(0.0f, ZBot * UVScale),
			FVector2D(Width * UVScale, ZBot * UVScale),
			FVector2D(Width * UVScale, ZS * UVScale),
			FVector2D(0.0f, ZS * UVScale));
	}

	Builder.ApplyToComponent(RampMesh, bCreatePhysicsCollision);

	// 精确凸包碰撞
	RampMesh->ClearCollisionConvexMeshes();
	if (bCreatePhysicsCollision)
	{
		RampMesh->bUseComplexAsSimpleCollision = false;
		TArray<FVector> Hull;
		Hull.Reserve(8);
		Hull.Add(FVector(-HalfRun, -HalfW, ZBot));
		Hull.Add(FVector(-HalfRun,  HalfW, ZBot));
		Hull.Add(FVector( HalfRun, -HalfW, ZBot));
		Hull.Add(FVector( HalfRun,  HalfW, ZBot));
		if (ZS - ZBot > 0.1f)
		{
			Hull.Add(FVector(-HalfRun, -HalfW, ZS));
			Hull.Add(FVector(-HalfRun,  HalfW, ZS));
		}
		if (ZE - ZBot > 0.1f)
		{
			Hull.Add(FVector(HalfRun, -HalfW, ZE));
			Hull.Add(FVector(HalfRun,  HalfW, ZE));
		}
		RampMesh->AddCollisionConvexMesh(Hull);
		RampMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		RampMesh->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Block);
	}
	else
	{
		RampMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	UMaterialInterface* MatToUse = RampParams.RampMaterial.Get();
	if (!MatToUse)
	{
		MatToUse = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
	}
	RampMesh->SetMaterial(0, MatToUse);

	const float ZExtent = FMath::Max(FMath::Abs(ZS), FMath::Abs(ZE)) + 10.0f;
	UpdateCollisionBox(HalfRun, HalfW, ZExtent);
}

void AWorldCreationRampActor::UpdateCollisionBox(float HalfRun, float HalfW, float ZExtent)
{
	if (!CollisionBox)
	{
		return;
	}
	CollisionBox->SetBoxExtent(FVector(HalfRun, HalfW, FMath::Max(ZExtent, 10.0f)));
}

#if WITH_EDITOR
void AWorldCreationRampActor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	UpdateActorTransformFromParams();
	RebuildMesh();
}

void AWorldCreationRampActor::PostEditMove(bool bFinished)
{
	Super::PostEditMove(bFinished);
	SyncParametersFromActorTransform();
}

void AWorldCreationRampActor::PostEditUndo()
{
	Super::PostEditUndo();
	UpdateActorTransformFromParams();
	RebuildMesh();
}
#endif
