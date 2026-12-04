// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

/**
 * Shared procedural mesh builder for WorldCreation architectural actors.
 * Guarantees single-sided UE front-face winding, valid normals/tangents,
 * and consistent world-scale planar UVs without duplicate backfaces.
 */
class WORLDCREATION_API FWorldCreationMeshBuilder
{
public:
	static constexpr float DefaultUVScale = 0.01f; // 100 cm = 1 UV tile

	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FColor> Colors;
	TArray<FProcMeshTangent> Tangents;

	void Reset();

	/** Add a single-sided triangle oriented so its front face matches DesiredNormal. */
	void AddTriangle(
		const FVector& A,
		const FVector& B,
		const FVector& C,
		const FVector& DesiredNormal,
		const FVector2D& UVA,
		const FVector2D& UVB,
		const FVector2D& UVC);

	/** Add a single-sided quad (perimeter V0 -> V1 -> V2 -> V3) oriented to DesiredNormal. */
	void AddQuad(
		const FVector& V0,
		const FVector& V1,
		const FVector& V2,
		const FVector& V3,
		const FVector& DesiredNormal,
		const FVector2D& UV0,
		const FVector2D& UV1,
		const FVector2D& UV2,
		const FVector2D& UV3);

	/** Add a single-sided quad with automatic box-projected world-scale UVs. */
	void AddQuadAutoUV(
		const FVector& V0,
		const FVector& V1,
		const FVector& V2,
		const FVector& V3,
		const FVector& DesiredNormal,
		float UVScale = DefaultUVScale);

	/** Compute a stable tangent vector orthogonal to Normal. */
	static FProcMeshTangent ComputeTangent(const FVector& Normal);

	/** Compute planar box-projected UV for a local position and surface normal. */
	static FVector2D ComputePlanarUV(const FVector& Pos, const FVector& Normal, float UVScale = DefaultUVScale);

	/** Upload built geometry into a section of a ProceduralMeshComponent. */
	void ApplyToComponent(UProceduralMeshComponent* Component, bool bCreateCollision = true, int32 SectionIndex = 0, bool bClearExistingSections = true) const;

	bool IsEmpty() const { return Vertices.Num() == 0 || Triangles.Num() == 0; }
};
