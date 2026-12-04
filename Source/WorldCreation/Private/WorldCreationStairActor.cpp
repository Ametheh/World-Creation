// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationStairActor.h"
#include "WorldCreationMeshBuilder.h"
#include "ProceduralMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Materials/Material.h"
#include "MaterialDomain.h"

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

	const float StepDepth = RunLength / static_cast<float>(N);
	const float StepHeight = TotalH / static_cast<float>(N);
	const float UVScale = FWorldCreationMeshBuilder::DefaultUVScale;

	FWorldCreationMeshBuilder Builder;

	// 局部坐标：X ∈ [-HalfRun, +HalfRun] (前进方向), Y ∈ [-HalfW, +HalfW], Z ∈ [0, TotalH]
	for (int32 i = 0; i < N; i++)
	{
		const float D0 = static_cast<float>(i) * StepDepth;
		const float D1 = static_cast<float>(i + 1) * StepDepth;
		const float X0 = -HalfRun + D0;
		const float X1 = -HalfRun + D1;
		const float Z0 = static_cast<float>(i) * StepHeight;
		const float Z1 = static_cast<float>(i + 1) * StepHeight;

		// 1. 踏面（顶面，法线 +Z）
		Builder.AddQuad(
			FVector(X0, -HalfW, Z1), FVector(X0, HalfW, Z1),
			FVector(X1, HalfW, Z1), FVector(X1, -HalfW, Z1),
			FVector::UpVector,
			FVector2D(D0 * UVScale, 0.0f),
			FVector2D(D0 * UVScale, Width * UVScale),
			FVector2D(D1 * UVScale, Width * UVScale),
			FVector2D(D1 * UVScale, 0.0f));

		// 2. 踢面（前立面，法线 -X）
		Builder.AddQuad(
			FVector(X0, -HalfW, Z0), FVector(X0, HalfW, Z0),
			FVector(X0, HalfW, Z1), FVector(X0, -HalfW, Z1),
			FVector(-1, 0, 0),
			FVector2D(0.0f, Z0 * UVScale),
			FVector2D(Width * UVScale, Z0 * UVScale),
			FVector2D(Width * UVScale, Z1 * UVScale),
			FVector2D(0.0f, Z1 * UVScale));

		// 3. 左侧完整实体立面（从 Z=0 到 Z=Z1，无重叠且天然封闭，法线 -Y）
		Builder.AddQuad(
			FVector(X0, -HalfW, 0.0f), FVector(X1, -HalfW, 0.0f),
			FVector(X1, -HalfW, Z1), FVector(X0, -HalfW, Z1),
			FVector(0, -1, 0),
			FVector2D(D0 * UVScale, 0.0f),
			FVector2D(D1 * UVScale, 0.0f),
			FVector2D(D1 * UVScale, Z1 * UVScale),
			FVector2D(D0 * UVScale, Z1 * UVScale));

		// 4. 右侧完整实体立面（从 Z=0 到 Z=Z1，法线 +Y）
		Builder.AddQuad(
			FVector(X0, HalfW, 0.0f), FVector(X1, HalfW, 0.0f),
			FVector(X1, HalfW, Z1), FVector(X0, HalfW, Z1),
			FVector(0, 1, 0),
			FVector2D(D0 * UVScale, 0.0f),
			FVector2D(D1 * UVScale, 0.0f),
			FVector2D(D1 * UVScale, Z1 * UVScale),
			FVector2D(D0 * UVScale, Z1 * UVScale));
	}

	// 5. 底面（Z = 0，法线 -Z）
	Builder.AddQuad(
		FVector(-HalfRun, -HalfW, 0.0f), FVector(HalfRun, -HalfW, 0.0f),
		FVector(HalfRun, HalfW, 0.0f), FVector(-HalfRun, HalfW, 0.0f),
		FVector::DownVector,
		FVector2D(0.0f, 0.0f),
		FVector2D(RunLength * UVScale, 0.0f),
		FVector2D(RunLength * UVScale, Width * UVScale),
		FVector2D(0.0f, Width * UVScale));

	// 6. 背面（X = +HalfRun，法线 +X）
	Builder.AddQuad(
		FVector(HalfRun, -HalfW, 0.0f), FVector(HalfRun, HalfW, 0.0f),
		FVector(HalfRun, HalfW, TotalH), FVector(HalfRun, -HalfW, TotalH),
		FVector(1, 0, 0),
		FVector2D(0.0f, 0.0f),
		FVector2D(Width * UVScale, 0.0f),
		FVector2D(Width * UVScale, TotalH * UVScale),
		FVector2D(0.0f, TotalH * UVScale));

	Builder.ApplyToComponent(StairMesh, bCreatePhysicsCollision);

	// 简洁凸包碰撞
	StairMesh->ClearCollisionConvexMeshes();
	if (bCreatePhysicsCollision)
	{
		StairMesh->bUseComplexAsSimpleCollision = false;
		if (StairParams.bUseRampSimpleCollision)
		{
			// 单一平滑斜坡楔体，角色走动无台阶卡顿
			TArray<FVector> WedgeHull = {
				FVector(-HalfRun, -HalfW, 0.0f),
				FVector(-HalfRun,  HalfW, 0.0f),
				FVector( HalfRun, -HalfW, 0.0f),
				FVector( HalfRun,  HalfW, 0.0f),
				FVector( HalfRun, -HalfW, TotalH),
				FVector( HalfRun,  HalfW, TotalH)
			};
			StairMesh->AddCollisionConvexMesh(WedgeHull);
		}
		else
		{
			// 逐级台阶凸包
			for (int32 i = 0; i < N; i++)
			{
				const float X0 = -HalfRun + static_cast<float>(i) * StepDepth;
				const float X1 = -HalfRun + static_cast<float>(i + 1) * StepDepth;
				const float Z1 = static_cast<float>(i + 1) * StepHeight;
				TArray<FVector> StepHull = {
					FVector(X0, -HalfW, 0.0f), FVector(X1, -HalfW, 0.0f),
					FVector(X1,  HalfW, 0.0f), FVector(X0,  HalfW, 0.0f),
					FVector(X0, -HalfW, Z1),   FVector(X1, -HalfW, Z1),
					FVector(X1,  HalfW, Z1),   FVector(X0,  HalfW, Z1)
				};
				StairMesh->AddCollisionConvexMesh(StepHull);
			}
		}
		StairMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		StairMesh->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Block);
	}
	else
	{
		StairMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	// 直接赋予材质，不再每次重建泄漏动态双面材质实例
	UMaterialInterface* MatToUse = StairParams.StairMaterial.Get();
	if (!MatToUse)
	{
		MatToUse = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
	}
	StairMesh->SetMaterial(0, MatToUse);

	UpdateCollisionBox(HalfRun, HalfW, TotalH);
}

void AWorldCreationStairActor::UpdateCollisionBox(float HalfRun, float HalfW, float TotalH)
{
	if (!CollisionBox)
	{
		return;
	}
	CollisionBox->SetBoxExtent(FVector(HalfRun, HalfW, TotalH));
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
