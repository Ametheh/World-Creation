// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationBlockActor.h"
#include "WorldCreationMeshBuilder.h"
#include "ProceduralMeshComponent.h"
#include "Materials/Material.h"
#include "MaterialDomain.h"

AWorldCreationBlockActor::AWorldCreationBlockActor()
{
	PrimaryActorTick.bCanEverTick = false;

	BlockMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("BlockMesh"));
	RootComponent = BlockMesh;
	BlockMesh->SetMobility(EComponentMobility::Movable);
	BlockMesh->bUseComplexAsSimpleCollision = false;
}

void AWorldCreationBlockActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RebuildMesh();
}

void AWorldCreationBlockActor::PostLoad()
{
	Super::PostLoad();
	RebuildMesh();
}

void AWorldCreationBlockActor::SetCreateCollision(bool bCreate)
{
	if (bCreatePhysicsCollision != bCreate)
	{
		bCreatePhysicsCollision = bCreate;
		RebuildMesh();
	}
}

void AWorldCreationBlockActor::UpdateActorTransformFromParams()
{
	const FVector TargetLoc(
		BlockParams.Location.X,
		BlockParams.Location.Y,
		BlockParams.Location.Z + BlockParams.ZOffset);
	SetActorLocationAndRotation(TargetLoc, FRotator(0.0f, BlockParams.Yaw, 0.0f));
}

void AWorldCreationBlockActor::SetBlockParameters(const FBlockParameters& InParams)
{
	BlockParams = InParams;
	BlockParams.Width = FMath::Max(BlockParams.Width, 2.0f);
	BlockParams.Depth = FMath::Max(BlockParams.Depth, 2.0f);
	BlockParams.Height = FMath::Max(BlockParams.Height, 2.0f);
	BlockParams.CylinderSides = FMath::Clamp(BlockParams.CylinderSides, 6, 64);

	UpdateActorTransformFromParams();
	RebuildMesh();
}

void AWorldCreationBlockActor::SyncParametersFromActorTransform()
{
	const FVector Loc = GetActorLocation();
	const FRotator Rot = GetActorRotation();
	const FVector Scale = GetActorScale3D();

	BlockParams.Location = FVector(Loc.X, Loc.Y, Loc.Z - BlockParams.ZOffset);
	BlockParams.Yaw = Rot.Yaw;

	// 若通过 Gizmo 进行了缩放，则烘焙进尺寸参数并重置缩放为 1，保证 UV 与后续编辑一致
	if (!Scale.Equals(FVector::OneVector, 0.001f))
	{
		BlockParams.Width = FMath::Max(2.0f, BlockParams.Width * FMath::Abs(Scale.X));
		BlockParams.Depth = FMath::Max(2.0f, BlockParams.Depth * FMath::Abs(Scale.Y));
		BlockParams.Height = FMath::Max(2.0f, BlockParams.Height * FMath::Abs(Scale.Z));
		SetActorScale3D(FVector::OneVector);
		RebuildMesh();
	}
}

void AWorldCreationBlockActor::RebuildMesh()
{
	if (!BlockMesh)
	{
		return;
	}

	const float W = FMath::Max(BlockParams.Width, 2.0f);
	const float D = FMath::Max(BlockParams.Depth, 2.0f);
	const float H = FMath::Max(BlockParams.Height, 2.0f);
	const float HX = W * 0.5f;
	const float HY = D * 0.5f;
	const float UVScale = FWorldCreationMeshBuilder::DefaultUVScale;

	FWorldCreationMeshBuilder Builder;
	TArray<FVector> ConvexHull;

	if (BlockParams.Shape == EWorldCreationBlockShape::RoundColumn)
	{
		const int32 Sides = FMath::Clamp(BlockParams.CylinderSides, 6, 64);
		const float ApproxCircum = PI * (3.0f * (HX + HY) - FMath::Sqrt((3.0f * HX + HY) * (HX + 3.0f * HY)));

		const FVector CenterBot(0.0f, 0.0f, 0.0f);
		const FVector CenterTop(0.0f, 0.0f, H);
		const FVector2D CenterUV(0.0f, 0.0f);

		TArray<FVector> BotRing;
		TArray<FVector> TopRing;
		BotRing.Reserve(Sides);
		TopRing.Reserve(Sides);

		for (int32 i = 0; i < Sides; ++i)
		{
			const float Angle = (2.0f * PI * static_cast<float>(i)) / static_cast<float>(Sides);
			const float X = HX * FMath::Cos(Angle);
			const float Y = HY * FMath::Sin(Angle);
			BotRing.Add(FVector(X, Y, 0.0f));
			TopRing.Add(FVector(X, Y, H));
		}

		for (int32 i = 0; i < Sides; ++i)
		{
			const int32 Next = (i + 1) % Sides;
			const FVector& B0 = BotRing[i];
			const FVector& B1 = BotRing[Next];
			const FVector& T0 = TopRing[i];
			const FVector& T1 = TopRing[Next];

			const float MidAngle = (2.0f * PI * (static_cast<float>(i) + 0.5f)) / static_cast<float>(Sides);
			const FVector OutNormal = FVector(FMath::Cos(MidAngle) / HX, FMath::Sin(MidAngle) / HY, 0.0f).GetSafeNormal();

			const float U0 = (ApproxCircum * static_cast<float>(i) / static_cast<float>(Sides)) * UVScale;
			const float U1 = (ApproxCircum * static_cast<float>(i + 1) / static_cast<float>(Sides)) * UVScale;
			const float VTop = H * UVScale;

			Builder.AddQuad(
				B0, B1, T1, T0,
				OutNormal,
				FVector2D(U0, 0.0f), FVector2D(U1, 0.0f), FVector2D(U1, VTop), FVector2D(U0, VTop));

			Builder.AddTriangle(
				CenterTop, T0, T1, FVector(0.0f, 0.0f, 1.0f),
				CenterUV, FVector2D(T0.X * UVScale, T0.Y * UVScale), FVector2D(T1.X * UVScale, T1.Y * UVScale));

			Builder.AddTriangle(
				CenterBot, B1, B0, FVector(0.0f, 0.0f, -1.0f),
				CenterUV, FVector2D(B1.X * UVScale, B1.Y * UVScale), FVector2D(B0.X * UVScale, B0.Y * UVScale));
		}

		// 凸包碰撞（边数过多时降采样至 16 边形以保持物理高效）
		const int32 HullStep = (Sides > 20) ? FMath::Max(1, Sides / 16) : 1;
		for (int32 i = 0; i < Sides; i += HullStep)
		{
			ConvexHull.Add(BotRing[i]);
			ConvexHull.Add(TopRing[i]);
		}
	}
	else
	{
		// 方柱 / 过梁 / 掩体盒
		const FVector B0(-HX, -HY, 0.0f);
		const FVector B1( HX, -HY, 0.0f);
		const FVector B2( HX,  HY, 0.0f);
		const FVector B3(-HX,  HY, 0.0f);

		const FVector T0(-HX, -HY, H);
		const FVector T1( HX, -HY, H);
		const FVector T2( HX,  HY, H);
		const FVector T3(-HX,  HY, H);

		Builder.AddQuadAutoUV(B0, B1, T1, T0, FVector( 0.0f, -1.0f,  0.0f), UVScale);
		Builder.AddQuadAutoUV(B1, B2, T2, T1, FVector( 1.0f,  0.0f,  0.0f), UVScale);
		Builder.AddQuadAutoUV(B2, B3, T3, T2, FVector( 0.0f,  1.0f,  0.0f), UVScale);
		Builder.AddQuadAutoUV(B3, B0, T0, T3, FVector(-1.0f,  0.0f,  0.0f), UVScale);
		Builder.AddQuadAutoUV(T0, T1, T2, T3, FVector( 0.0f,  0.0f,  1.0f), UVScale);
		Builder.AddQuadAutoUV(B3, B2, B1, B0, FVector( 0.0f,  0.0f, -1.0f), UVScale);

		ConvexHull = { B0, B1, B2, B3, T0, T1, T2, T3 };
	}

	Builder.ApplyToComponent(BlockMesh, bCreatePhysicsCollision, 0);

	BlockMesh->ClearCollisionConvexMeshes();
	if (bCreatePhysicsCollision && ConvexHull.Num() >= 4)
	{
		BlockMesh->bUseComplexAsSimpleCollision = false;
		BlockMesh->AddCollisionConvexMesh(ConvexHull);
		BlockMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		BlockMesh->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Block);
	}
	else
	{
		BlockMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	UMaterialInterface* MatToUse = BlockParams.BlockMaterial.Get();
	if (!MatToUse)
	{
		MatToUse = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
	}
	BlockMesh->SetMaterial(0, MatToUse);
}

#if WITH_EDITOR
void AWorldCreationBlockActor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	UpdateActorTransformFromParams();
	RebuildMesh();
}

void AWorldCreationBlockActor::PostEditMove(bool bFinished)
{
	Super::PostEditMove(bFinished);
	SyncParametersFromActorTransform();
}

void AWorldCreationBlockActor::PostEditUndo()
{
	Super::PostEditUndo();
	UpdateActorTransformFromParams();
	RebuildMesh();
}
#endif
