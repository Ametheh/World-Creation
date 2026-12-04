// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationFloorActor.h"
#include "WorldCreationMeshBuilder.h"
#include "ProceduralMeshComponent.h"
#include "Materials/Material.h"
#include "MaterialDomain.h"

AWorldCreationFloorActor::AWorldCreationFloorActor()
{
	PrimaryActorTick.bCanEverTick = false;

	FloorMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("FloorMesh"));
	RootComponent = FloorMesh;

	FloorMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	FloorMesh->SetCollisionObjectType(ECC_WorldStatic);
	FloorMesh->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Block);
	FloorMesh->bUseComplexAsSimpleCollision = false;

	FloorParams.Thickness = 20.0f;
	FloorParams.Height = 0.0f;
}

void AWorldCreationFloorActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	LastSyncedTransform = GetActorTransform();
	bHasSyncedTransform = true;
	RebuildMesh();
}

void AWorldCreationFloorActor::PostLoad()
{
	Super::PostLoad();
	LastSyncedTransform = GetActorTransform();
	bHasSyncedTransform = true;
	RebuildMesh();
}

void AWorldCreationFloorActor::SetCreateCollision(bool bCreate)
{
	bCreatePhysicsCollision = bCreate;
	if (FloorMesh)
	{
		FloorMesh->SetCollisionEnabled(bCreate ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
}

void AWorldCreationFloorActor::SetFloorParameters(const FFloorParameters& InParams)
{
	FloorParams = InParams;
	FloorParams.Thickness = FMath::Max(FloorParams.Thickness, 1.0f);
	RebuildMesh();
}

void AWorldCreationFloorActor::SetVertices(const TArray<FVector>& InVertices)
{
	Vertices = InVertices;
	LastSyncedTransform = GetActorTransform();
	bHasSyncedTransform = true;
	RebuildMesh();
}

void AWorldCreationFloorActor::AddVertex(const FVector& Vertex)
{
	Vertices.Add(Vertex);
	RebuildMesh();
}

void AWorldCreationFloorActor::UpdateVertex(int32 Index, const FVector& NewVertex)
{
	if (Vertices.IsValidIndex(Index))
	{
		Vertices[Index] = NewVertex;
		RebuildMesh();
	}
}

void AWorldCreationFloorActor::SyncParametersFromActorTransform()
{
	const FTransform CurrentTransform = GetActorTransform();
	if (!bHasSyncedTransform)
	{
		LastSyncedTransform = CurrentTransform;
		bHasSyncedTransform = true;
		return;
	}

	if (CurrentTransform.Equals(LastSyncedTransform, 0.01f))
	{
		return;
	}

	const FTransform DeltaTransform = LastSyncedTransform.Inverse() * CurrentTransform;
	// Transform each stored world vertex from old actor space into new world space
	for (FVector& V : Vertices)
	{
		const FVector LocalInOld = LastSyncedTransform.InverseTransformPosition(V);
		V = CurrentTransform.TransformPosition(LocalInOld);
	}
	FloorParams.Height += (CurrentTransform.GetLocation().Z - LastSyncedTransform.GetLocation().Z);
	LastSyncedTransform = CurrentTransform;

	// Re-orient actor rotation back to identity if only translation is desired? Keep transform synced & rebuild!
	RebuildMesh();
}

FVector AWorldCreationFloorActor::GetFloorCenter() const
{
	if (Vertices.Num() == 0)
	{
		return FVector::ZeroVector;
	}

	FVector Sum = FVector::ZeroVector;
	for (const FVector& V : Vertices)
	{
		Sum += V;
	}
	return Sum / static_cast<float>(Vertices.Num());
}

bool AWorldCreationFloorActor::IsPolygonValid() const
{
	return Vertices.Num() >= 3;
}

TArray<int32> AWorldCreationFloorActor::Triangulate(bool& bOutIsCCW) const
{
	TArray<int32> Indices;
	const int32 N = Vertices.Num();
	bOutIsCCW = true;
	if (N < 3)
	{
		return Indices;
	}

	auto Cross2D = [&](const FVector& A, const FVector& B, const FVector& C) -> float
	{
		return (B.X - A.X) * (C.Y - A.Y) - (C.X - A.X) * (B.Y - A.Y);
	};

	float TotalArea = 0.0f;
	for (int32 i = 0; i < N; i++)
	{
		const int32 j = (i + 1) % N;
		TotalArea += Vertices[i].X * Vertices[j].Y - Vertices[j].X * Vertices[i].Y;
	}
	bOutIsCCW = TotalArea > 0.0f;

	if (N == 3)
	{
		if (bOutIsCCW)
		{
			Indices = { 0, 1, 2 };
		}
		else
		{
			Indices = { 0, 2, 1 };
		}
		return Indices;
	}

	TArray<int32> Working;
	Working.Reserve(N);
	if (bOutIsCCW)
	{
		for (int32 i = 0; i < N; i++) Working.Add(i);
	}
	else
	{
		for (int32 i = N - 1; i >= 0; i--) Working.Add(i);
	}

	auto PointInTriangle = [&](int32 AIdx, int32 BIdx, int32 CIdx, int32 PIdx) -> bool
	{
		const FVector& A = Vertices[AIdx];
		const FVector& B = Vertices[BIdx];
		const FVector& C = Vertices[CIdx];
		const FVector& P = Vertices[PIdx];

		const float Eps = -0.001f;
		return Cross2D(A, B, P) >= Eps && Cross2D(B, C, P) >= Eps && Cross2D(C, A, P) >= Eps;
	};

	while (Working.Num() > 3)
	{
		const int32 M = Working.Num();
		bool bFoundEar = false;

		for (int32 i = 0; i < M && !bFoundEar; i++)
		{
			const int32 Prev = Working[(i - 1 + M) % M];
			const int32 Curr = Working[i];
			const int32 Next = Working[(i + 1) % M];

			if (Cross2D(Vertices[Prev], Vertices[Curr], Vertices[Next]) <= 0.0f)
			{
				continue;
			}

			bool bIsEar = true;
			for (int32 j = 0; j < M; j++)
			{
				const int32 TestIdx = Working[j];
				if (TestIdx == Prev || TestIdx == Curr || TestIdx == Next)
				{
					continue;
				}
				if (PointInTriangle(Prev, Curr, Next, TestIdx))
				{
					bIsEar = false;
					break;
				}
			}

			if (bIsEar)
			{
				Indices.Add(Prev);
				Indices.Add(Curr);
				Indices.Add(Next);
				Working.RemoveAt(i);
				bFoundEar = true;
			}
		}

		if (!bFoundEar)
		{
			for (int32 i = 1; i < Working.Num() - 1; i++)
			{
				Indices.Add(Working[0]);
				Indices.Add(Working[i]);
				Indices.Add(Working[i + 1]);
			}
			break;
		}
	}

	if (Working.Num() == 3)
	{
		Indices.Add(Working[0]);
		Indices.Add(Working[1]);
		Indices.Add(Working[2]);
	}

	return Indices;
}

void AWorldCreationFloorActor::RebuildMesh()
{
	if (!FloorMesh)
	{
		return;
	}

	if (!IsPolygonValid())
	{
		FloorMesh->ClearAllMeshSections();
		FloorMesh->ClearCollisionConvexMeshes();
		return;
	}

	const float UVScale = FWorldCreationMeshBuilder::DefaultUVScale;
	const float Thickness = FMath::Max(FloorParams.Thickness, 1.0f);
	const float TopZ = FloorParams.Height;
	const float BotZ = TopZ - Thickness;
	const FTransform ActorTransform = GetActorTransform();

	auto WorldToLocal = [&](float X, float Y, float Z) -> FVector
	{
		return ActorTransform.InverseTransformPosition(FVector(X, Y, Z));
	};

	bool bIsCCW = true;
	const TArray<int32> TopTris = Triangulate(bIsCCW);

	FWorldCreationMeshBuilder Builder;

	// 1. 顶面 & 底面（单面正确绕序 + 世界比例 UV）
	TArray<TArray<FVector>> ConvexPrisms;
	for (int32 i = 0; i + 2 < TopTris.Num(); i += 3)
	{
		const FVector& VA = Vertices[TopTris[i]];
		const FVector& VB = Vertices[TopTris[i + 1]];
		const FVector& VC = Vertices[TopTris[i + 2]];

		const FVector TopA = WorldToLocal(VA.X, VA.Y, TopZ);
		const FVector TopB = WorldToLocal(VB.X, VB.Y, TopZ);
		const FVector TopC = WorldToLocal(VC.X, VC.Y, TopZ);

		const FVector BotA = WorldToLocal(VA.X, VA.Y, BotZ);
		const FVector BotB = WorldToLocal(VB.X, VB.Y, BotZ);
		const FVector BotC = WorldToLocal(VC.X, VC.Y, BotZ);

		const FVector2D UVA(VA.X * UVScale, VA.Y * UVScale);
		const FVector2D UVB(VB.X * UVScale, VB.Y * UVScale);
		const FVector2D UVC(VC.X * UVScale, VC.Y * UVScale);

		Builder.AddTriangle(TopA, TopB, TopC, FVector::UpVector, UVA, UVB, UVC);
		Builder.AddTriangle(BotA, BotB, BotC, FVector::DownVector, UVA, UVB, UVC);

		// 每个三角柱体作为一个凸包，确保凹多边形楼板也有精确简单碰撞
		if (bCreatePhysicsCollision)
		{
			ConvexPrisms.Add({ TopA, TopB, TopC, BotA, BotB, BotC });
		}
	}

	// 2. 侧面（根据多边形绕序确保法线朝外）
	const int32 N = Vertices.Num();
	for (int32 i = 0; i < N; i++)
	{
		const FVector& V1 = Vertices[i];
		const FVector& V2 = Vertices[(i + 1) % N];

		FVector EdgeDir2D(V2.X - V1.X, V2.Y - V1.Y, 0.0f);
		const float EdgeLen = EdgeDir2D.Size();
		if (EdgeLen < 0.05f)
		{
			continue;
		}
		EdgeDir2D /= EdgeLen;

		// CCW 多边形中 EdgeDir x Up 指向外侧；CW 多边形取反
		FVector WorldOutNormal = FVector::CrossProduct(EdgeDir2D, FVector::UpVector).GetSafeNormal();
		if (!bIsCCW)
		{
			WorldOutNormal = -WorldOutNormal;
		}
		const FVector LocalOutNormal = ActorTransform.InverseTransformVectorNoScale(WorldOutNormal).GetSafeNormal();

		const FVector BL = WorldToLocal(V1.X, V1.Y, BotZ);
		const FVector BR = WorldToLocal(V2.X, V2.Y, BotZ);
		const FVector TR = WorldToLocal(V2.X, V2.Y, TopZ);
		const FVector TL = WorldToLocal(V1.X, V1.Y, TopZ);

		Builder.AddQuad(
			BL, BR, TR, TL,
			LocalOutNormal,
			FVector2D(0.0f, 0.0f),
			FVector2D(EdgeLen * UVScale, 0.0f),
			FVector2D(EdgeLen * UVScale, Thickness * UVScale),
			FVector2D(0.0f, Thickness * UVScale));
	}

	Builder.ApplyToComponent(FloorMesh, bCreatePhysicsCollision);

	FloorMesh->ClearCollisionConvexMeshes();
	if (bCreatePhysicsCollision)
	{
		FloorMesh->bUseComplexAsSimpleCollision = false;
		for (const TArray<FVector>& Prism : ConvexPrisms)
		{
			FloorMesh->AddCollisionConvexMesh(Prism);
		}
		FloorMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		FloorMesh->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Block);
	}
	else
	{
		FloorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	UMaterialInterface* MatToUse = FloorParams.FloorMaterial.Get();
	if (!MatToUse)
	{
		MatToUse = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
	}
	FloorMesh->SetMaterial(0, MatToUse);
}

#if WITH_EDITOR
void AWorldCreationFloorActor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	RebuildMesh();
}

void AWorldCreationFloorActor::PostEditMove(bool bFinished)
{
	Super::PostEditMove(bFinished);
	SyncParametersFromActorTransform();
}

void AWorldCreationFloorActor::PostEditUndo()
{
	Super::PostEditUndo();
	LastSyncedTransform = GetActorTransform();
	bHasSyncedTransform = true;
	RebuildMesh();
}
#endif
