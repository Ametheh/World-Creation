// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationMeshBuilder.h"
#include "PhysicsEngine/BodySetup.h"

namespace
{
	int32 GWorldCreationRebuildSuppressDepth = 0;
	bool GWorldCreationCollisionDeferred = false;
}

void FWorldCreationMeshBuilder::Reset()
{
	Vertices.Reset();
	Triangles.Reset();
	Normals.Reset();
	UVs.Reset();
	Colors.Reset();
	Tangents.Reset();
}

FProcMeshTangent FWorldCreationMeshBuilder::ComputeTangent(const FVector& Normal)
{
	const FVector N = Normal.GetSafeNormal();
	FVector RefAxis = (FMath::Abs(FVector::DotProduct(N, FVector::UpVector)) > 0.99f)
		? FVector::ForwardVector
		: FVector::UpVector;
	FVector TangentDir = FVector::CrossProduct(N, RefAxis).GetSafeNormal();
	if (TangentDir.IsNearlyZero())
	{
		TangentDir = FVector::ForwardVector;
	}
	return FProcMeshTangent(TangentDir, false);
}

FVector2D FWorldCreationMeshBuilder::ComputePlanarUV(const FVector& Pos, const FVector& Normal, float UVScale)
{
	const FVector N = Normal.GetSafeNormal();
	const float AbsX = FMath::Abs(N.X);
	const float AbsY = FMath::Abs(N.Y);
	const float AbsZ = FMath::Abs(N.Z);

	if (AbsZ >= AbsX && AbsZ >= AbsY)
	{
		// Top / bottom projection
		return FVector2D(Pos.X * UVScale, Pos.Y * UVScale);
	}
	else if (AbsX >= AbsY)
	{
		// YZ plane projection
		return FVector2D(Pos.Y * UVScale, Pos.Z * UVScale);
	}
	else
	{
		// XZ plane projection
		return FVector2D(Pos.X * UVScale, Pos.Z * UVScale);
	}
}

void FWorldCreationMeshBuilder::AddTriangle(
	const FVector& A,
	const FVector& B,
	const FVector& C,
	const FVector& DesiredNormal,
	const FVector2D& UVA,
	const FVector2D& UVB,
	const FVector2D& UVC)
{
	const FVector GeoNormal = FVector::CrossProduct(C - A, B - A);
	if (GeoNormal.SizeSquared() < KINDA_SMALL_NUMBER * KINDA_SMALL_NUMBER)
	{
		return; // Skip degenerate zero-area triangle
	}

	FVector N = DesiredNormal.GetSafeNormal();
	if (N.IsNearlyZero())
	{
		N = GeoNormal.GetSafeNormal();
	}

	const int32 Base = Vertices.Num();
	Vertices.Add(A);
	Vertices.Add(B);
	Vertices.Add(C);

	// In UE's left-handed coordinate system, front-facing normal of (I0, I1, I2) is (V2 - V0) x (V1 - V0).
	if (FVector::DotProduct(GeoNormal, N) >= 0.0f)
	{
		Triangles.Add(Base);
		Triangles.Add(Base + 1);
		Triangles.Add(Base + 2);
	}
	else
	{
		Triangles.Add(Base);
		Triangles.Add(Base + 2);
		Triangles.Add(Base + 1);
	}

	const FProcMeshTangent Tangent = ComputeTangent(N);
	for (int32 i = 0; i < 3; ++i)
	{
		Normals.Add(N);
		Tangents.Add(Tangent);
		Colors.Add(FColor::White);
	}

	UVs.Add(UVA);
	UVs.Add(UVB);
	UVs.Add(UVC);
}

void FWorldCreationMeshBuilder::AddQuad(
	const FVector& V0,
	const FVector& V1,
	const FVector& V2,
	const FVector& V3,
	const FVector& DesiredNormal,
	const FVector2D& UV0,
	const FVector2D& UV1,
	const FVector2D& UV2,
	const FVector2D& UV3)
{
	const FVector GeoNormal1 = FVector::CrossProduct(V2 - V0, V1 - V0);
	const FVector GeoNormal2 = FVector::CrossProduct(V3 - V0, V2 - V0);
	const FVector CombinedNormal = GeoNormal1 + GeoNormal2;
	if (CombinedNormal.SizeSquared() < KINDA_SMALL_NUMBER * KINDA_SMALL_NUMBER)
	{
		return; // Skip degenerate zero-area quad
	}

	FVector N = DesiredNormal.GetSafeNormal();
	if (N.IsNearlyZero())
	{
		N = CombinedNormal.GetSafeNormal();
	}

	const int32 Base = Vertices.Num();
	Vertices.Add(V0);
	Vertices.Add(V1);
	Vertices.Add(V2);
	Vertices.Add(V3);

	const bool bMatchesFront = FVector::DotProduct(CombinedNormal, N) >= 0.0f;
	if (bMatchesFront)
	{
		if (GeoNormal1.SizeSquared() >= KINDA_SMALL_NUMBER * KINDA_SMALL_NUMBER)
		{
			Triangles.Add(Base);
			Triangles.Add(Base + 1);
			Triangles.Add(Base + 2);
		}
		if (GeoNormal2.SizeSquared() >= KINDA_SMALL_NUMBER * KINDA_SMALL_NUMBER)
		{
			Triangles.Add(Base);
			Triangles.Add(Base + 2);
			Triangles.Add(Base + 3);
		}
	}
	else
	{
		if (GeoNormal1.SizeSquared() >= KINDA_SMALL_NUMBER * KINDA_SMALL_NUMBER)
		{
			Triangles.Add(Base);
			Triangles.Add(Base + 2);
			Triangles.Add(Base + 1);
		}
		if (GeoNormal2.SizeSquared() >= KINDA_SMALL_NUMBER * KINDA_SMALL_NUMBER)
		{
			Triangles.Add(Base);
			Triangles.Add(Base + 3);
			Triangles.Add(Base + 2);
		}
	}

	const FProcMeshTangent Tangent = ComputeTangent(N);
	for (int32 i = 0; i < 4; ++i)
	{
		Normals.Add(N);
		Tangents.Add(Tangent);
		Colors.Add(FColor::White);
	}

	UVs.Add(UV0);
	UVs.Add(UV1);
	UVs.Add(UV2);
	UVs.Add(UV3);
}

void FWorldCreationMeshBuilder::AddQuadAutoUV(
	const FVector& V0,
	const FVector& V1,
	const FVector& V2,
	const FVector& V3,
	const FVector& DesiredNormal,
	float UVScale)
{
	const FVector N = DesiredNormal.GetSafeNormal();
	AddQuad(
		V0, V1, V2, V3, N,
		ComputePlanarUV(V0, N, UVScale),
		ComputePlanarUV(V1, N, UVScale),
		ComputePlanarUV(V2, N, UVScale),
		ComputePlanarUV(V3, N, UVScale)
	);
}

void FWorldCreationMeshBuilder::ApplyToComponent(UProceduralMeshComponent* Component, bool bCreateCollision, int32 SectionIndex, bool bClearExistingSections) const
{
	if (!Component || SectionIndex < 0)
	{
		return;
	}

	// CreateMeshSection resets the target section buffer internally, so overwriting an existing
	// section in place avoids the extra ClearMeshSection()/ClearAllMeshSections() collision update.
	if (bClearExistingSections && SectionIndex == 0)
	{
		if (IsEmpty())
		{
			Component->ClearAllMeshSections();
			return;
		}
		const int32 OldSectionCount = Component->GetNumSections();
		Component->CreateMeshSection(SectionIndex, Vertices, Triangles, Normals, UVs, Colors, Tangents, bCreateCollision);
		for (int32 Extra = OldSectionCount - 1; Extra > SectionIndex; --Extra)
		{
			if (Extra < Component->GetNumSections())
			{
				Component->ClearMeshSection(Extra);
			}
		}
		return;
	}

	if (bClearExistingSections)
	{
		Component->ClearAllMeshSections();
	}
	if (!IsEmpty())
	{
		Component->CreateMeshSection(SectionIndex, Vertices, Triangles, Normals, UVs, Colors, Tangents, bCreateCollision);
	}
	else if (SectionIndex < Component->GetNumSections())
	{
		Component->ClearMeshSection(SectionIndex);
	}
}

void FWorldCreationMeshBuilder::ApplyConvexCollision(UProceduralMeshComponent* Component, const TArray<TArray<FVector>>& ConvexHulls, bool bEnableCollision)
{
	if (!Component)
	{
		return;
	}

	if (!bEnableCollision)
	{
		if (Component->ProcMeshBodySetup && Component->ProcMeshBodySetup->AggGeom.ConvexElems.Num() > 0)
		{
			Component->ClearCollisionConvexMeshes();
		}
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return;
	}

	Component->bUseComplexAsSimpleCollision = false;
	Component->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Component->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Block);

	if (GWorldCreationCollisionDeferred)
	{
		// Interactive drag: drop the old hulls once so per-section uploads stay cheap;
		// the drag-end full rebuild restores collision via SetCollisionConvexMeshes below.
		if (Component->ProcMeshBodySetup && Component->ProcMeshBodySetup->AggGeom.ConvexElems.Num() > 0)
		{
			Component->ClearCollisionConvexMeshes();
		}
		return;
	}

	TArray<TArray<FVector>> ValidHulls;
	ValidHulls.Reserve(ConvexHulls.Num());
	for (const TArray<FVector>& Hull : ConvexHulls)
	{
		if (Hull.Num() >= 4)
		{
			ValidHulls.Add(Hull);
		}
	}
	Component->SetCollisionConvexMeshes(ValidHulls);
}

void FWorldCreationMeshBuilder::SetCollisionDeferred(bool bDefer)
{
	GWorldCreationCollisionDeferred = bDefer;
}

bool FWorldCreationMeshBuilder::IsCollisionDeferred()
{
	return GWorldCreationCollisionDeferred;
}

void FWorldCreationMeshBuilder::BeginSuppressRebuild()
{
	++GWorldCreationRebuildSuppressDepth;
}

void FWorldCreationMeshBuilder::EndSuppressRebuild()
{
	if (GWorldCreationRebuildSuppressDepth > 0)
	{
		--GWorldCreationRebuildSuppressDepth;
	}
}

bool FWorldCreationMeshBuilder::IsRebuildSuppressed()
{
	return GWorldCreationRebuildSuppressDepth > 0;
}
