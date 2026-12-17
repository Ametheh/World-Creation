// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationFloorActor.h"
#include "WorldCreationMeshBuilder.h"
#include "ProceduralMeshComponent.h"
#include "Materials/Material.h"
#include "MaterialDomain.h"

namespace FloorPolyUtil
{
	static float Cross2D(const FVector2D& A, const FVector2D& B, const FVector2D& C)
	{
		return (B.X - A.X) * (C.Y - A.Y) - (C.X - A.X) * (B.Y - A.Y);
	}

	static float SignedArea2D(const TArray<FVector2D>& Poly)
	{
		float Area = 0.0f;
		const int32 N = Poly.Num();
		for (int32 i = 0; i < N; ++i)
		{
			const FVector2D& A = Poly[i];
			const FVector2D& B = Poly[(i + 1) % N];
			Area += A.X * B.Y - B.X * A.Y;
		}
		return Area * 0.5f;
	}

	static bool PointInTriangle2D(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FVector2D& P)
	{
		const float Eps = -0.001f;
		return Cross2D(A, B, P) >= Eps && Cross2D(B, C, P) >= Eps && Cross2D(C, A, P) >= Eps;
	}

	static bool PointInPolygon2D(const TArray<FVector2D>& Poly, const FVector2D& P)
	{
		bool bInside = false;
		const int32 N = Poly.Num();
		for (int32 i = 0, j = N - 1; i < N; j = i++)
		{
			const FVector2D& Pi = Poly[i];
			const FVector2D& Pj = Poly[j];
			const bool bIntersect = ((Pi.Y > P.Y) != (Pj.Y > P.Y)) &&
				(P.X < (Pj.X - Pi.X) * (P.Y - Pi.Y) / (Pj.Y - Pi.Y + KINDA_SMALL_NUMBER) + Pi.X);
			if (bIntersect)
			{
				bInside = !bInside;
			}
		}
		return bInside;
	}
}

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

void AWorldCreationFloorActor::SetFloorGeometry(const FFloorParameters& InParams, const TArray<FVector>& InVertices)
{
	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		SetFloorParameters(InParams);
		SetVertices(InVertices);
	}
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

void AWorldCreationFloorActor::AddHole(const TArray<FVector>& HoleVertices)
{
	if (HoleVertices.Num() < 3)
	{
		return;
	}
	FFloorHole NewHole;
	NewHole.Vertices = HoleVertices;
	Holes.Add(MoveTemp(NewHole));
	RebuildMesh();
}

void AWorldCreationFloorActor::RemoveHole(int32 Index)
{
	if (!Holes.IsValidIndex(Index))
	{
		return;
	}
	Holes.RemoveAt(Index);
	RebuildMesh();
}

void AWorldCreationFloorActor::ClearHoles()
{
	Holes.Empty();
	RebuildMesh();
}

bool AWorldCreationFloorActor::ContainsPoint2D(const FVector2D& Point2D) const
{
	if (Vertices.Num() < 3)
	{
		return false;
	}
	TArray<FVector2D> Outer2D;
	Outer2D.Reserve(Vertices.Num());
	for (const FVector& V : Vertices)
	{
		Outer2D.Add(FVector2D(V.X, V.Y));
	}
	return FloorPolyUtil::PointInPolygon2D(Outer2D, Point2D);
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

	auto TransformVertex = [&](FVector& V)
	{
		const FVector LocalInOld = LastSyncedTransform.InverseTransformPosition(V);
		V = CurrentTransform.TransformPosition(LocalInOld);
	};

	for (FVector& V : Vertices)
	{
		TransformVertex(V);
	}
	for (FFloorHole& Hole : Holes)
	{
		for (FVector& V : Hole.Vertices)
		{
			TransformVertex(V);
		}
	}

	FloorParams.Height += (CurrentTransform.GetLocation().Z - LastSyncedTransform.GetLocation().Z);
	LastSyncedTransform = CurrentTransform;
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

void AWorldCreationFloorActor::TriangulateWithHoles(TArray<FVector2D>& OutPolyVerts, TArray<int32>& OutTriangles, bool& bOutOuterIsCCW) const
{
	OutPolyVerts.Reset();
	OutTriangles.Reset();
	bOutOuterIsCCW = true;

	const int32 N = Vertices.Num();
	if (N < 3)
	{
		return;
	}

	// 1. 构建外边界并统一为 CCW
	TArray<FVector2D> Outer;
	Outer.Reserve(N);
	for (const FVector& V : Vertices)
	{
		Outer.Add(FVector2D(V.X, V.Y));
	}
	bOutOuterIsCCW = FloorPolyUtil::SignedArea2D(Outer) > 0.0f;
	if (!bOutOuterIsCCW)
	{
		Algo::Reverse(Outer);
	}

	// 2. 收集并规范化有效洞口（统一为 CW，按最右顶点 X 降序排列）
	struct FPreparedHole
	{
		TArray<FVector2D> Points; // CW
		int32 RightmostIdx = 0;
		float MaxX = -BIG_NUMBER;
	};

	TArray<FPreparedHole> ValidHoles;
	for (const FFloorHole& Hole : Holes)
	{
		if (Hole.Vertices.Num() < 3)
		{
			continue;
		}
		FPreparedHole Prep;
		Prep.Points.Reserve(Hole.Vertices.Num());
		for (const FVector& V : Hole.Vertices)
		{
			Prep.Points.Add(FVector2D(V.X, V.Y));
		}
		const float HoleArea = FloorPolyUtil::SignedArea2D(Prep.Points);
		if (FMath::Abs(HoleArea) < 1.0f)
		{
			continue;
		}
		// 洞口必须为 CW（面积 < 0）
		if (HoleArea > 0.0f)
		{
			Algo::Reverse(Prep.Points);
		}
		for (int32 i = 0; i < Prep.Points.Num(); ++i)
		{
			if (Prep.Points[i].X > Prep.MaxX)
			{
				Prep.MaxX = Prep.Points[i].X;
				Prep.RightmostIdx = i;
			}
		}
		ValidHoles.Add(MoveTemp(Prep));
	}

	ValidHoles.Sort([](const FPreparedHole& A, const FPreparedHole& B) { return A.MaxX > B.MaxX; });

	// 3. 逐个洞口通过 Eberly 水平射线桥接法并入外多边形
	TArray<FVector2D> Merged = MoveTemp(Outer);
	for (const FPreparedHole& Hole : ValidHoles)
	{
		const FVector2D M = Hole.Points[Hole.RightmostIdx];
		const int32 MCount = Merged.Num();

		// 沿 +X 射线寻找最近交点 I 所在的边
		float BestT = BIG_NUMBER;
		int32 HitEdgeStart = INDEX_NONE;
		FVector2D BestIntersect = M;

		for (int32 i = 0; i < MCount; ++i)
		{
			const FVector2D& A = Merged[i];
			const FVector2D& B = Merged[(i + 1) % MCount];

			// 仅考虑跨越 M.Y 且至少一端在 M.X 右侧的边
			const bool bStraddles = ((A.Y <= M.Y && B.Y > M.Y) || (B.Y <= M.Y && A.Y > M.Y));
			if (!bStraddles)
			{
				continue;
			}

			const float Denom = B.Y - A.Y;
			if (FMath::IsNearlyZero(Denom))
			{
				continue;
			}
			const float Alpha = (M.Y - A.Y) / Denom;
			const float Ix = A.X + Alpha * (B.X - A.X);
			if (Ix >= M.X - 0.001f)
			{
				const float DistX = Ix - M.X;
				if (DistX < BestT)
				{
					BestT = DistX;
					HitEdgeStart = i;
					BestIntersect = FVector2D(Ix, M.Y);
				}
			}
		}

		// 若射线未命中（如洞口越界），回退到距离 M 最近的可见顶点
		int32 BridgeOuterIdx = INDEX_NONE;
		if (HitEdgeStart != INDEX_NONE)
		{
			const int32 EdgeAIdx = HitEdgeStart;
			const int32 EdgeBIdx = (HitEdgeStart + 1) % MCount;
			const FVector2D& EA = Merged[EdgeAIdx];
			const FVector2D& EB = Merged[EdgeBIdx];

			// 选该边上 X 更大的端点 P
			int32 CandidatePIdx = (EA.X >= EB.X) ? EdgeAIdx : EdgeBIdx;
			const FVector2D P = Merged[CandidatePIdx];

			// 若交点正好在顶点上，直接连接
			if (BestIntersect.Equals(EA, 0.05f))
			{
				BridgeOuterIdx = EdgeAIdx;
			}
			else if (BestIntersect.Equals(EB, 0.05f))
			{
				BridgeOuterIdx = EdgeBIdx;
			}
			else
			{
				// 检查三角形 (M, BestIntersect, P) 内部是否有凹顶点（Reflex）遮挡
				int32 BestReflexIdx = INDEX_NONE;
				float BestAngle = BIG_NUMBER;
				float BestDistSq = BIG_NUMBER;

				// 确保三角形绕序用于 PointInTriangle2D (CCW)
				FVector2D TA = M, TB = BestIntersect, TC = P;
				if (FloorPolyUtil::Cross2D(TA, TB, TC) < 0.0f)
				{
					Swap(TB, TC);
				}

				for (int32 i = 0; i < MCount; ++i)
				{
					if (i == CandidatePIdx)
					{
						continue;
					}
					const FVector2D& Prev = Merged[(i - 1 + MCount) % MCount];
					const FVector2D& Curr = Merged[i];
					const FVector2D& Next = Merged[(i + 1) % MCount];

					// 凹顶点判定：CCW 多边形中 Cross2D(Prev, Curr, Next) < 0
					if (FloorPolyUtil::Cross2D(Prev, Curr, Next) >= 0.0f)
					{
						continue;
					}

					if (FloorPolyUtil::PointInTriangle2D(TA, TB, TC, Curr))
					{
						const FVector2D Dir = Curr - M;
						const float DistSq = Dir.SizeSquared();
						const float Angle = FMath::Abs(FMath::Atan2(Dir.Y, FMath::Max(Dir.X, 0.0001f)));
						if (Angle < BestAngle - 0.0001f || (FMath::IsNearlyEqual(Angle, BestAngle, 0.0001f) && DistSq < BestDistSq))
						{
							BestAngle = Angle;
							BestDistSq = DistSq;
							BestReflexIdx = i;
						}
					}
				}

				BridgeOuterIdx = (BestReflexIdx != INDEX_NONE) ? BestReflexIdx : CandidatePIdx;
			}
		}
		else
		{
			float MinDistSq = BIG_NUMBER;
			for (int32 i = 0; i < MCount; ++i)
			{
				const float DistSq = FVector2D::DistSquared(M, Merged[i]);
				if (DistSq < MinDistSq)
				{
					MinDistSq = DistSq;
					BridgeOuterIdx = i;
				}
			}
		}

		if (BridgeOuterIdx != INDEX_NONE)
		{
			// 拼接新多边形：[0..BridgeOuterIdx] + [Hole 从 RightmostIdx 绕一圈回 RightmostIdx] + [BridgeOuterIdx..End]
			TArray<FVector2D> NextMerged;
			const int32 HCount = Hole.Points.Num();
			NextMerged.Reserve(MCount + HCount + 2);

			for (int32 i = 0; i <= BridgeOuterIdx; ++i)
			{
				NextMerged.Add(Merged[i]);
			}
			for (int32 k = 0; k <= HCount; ++k)
			{
				NextMerged.Add(Hole.Points[(Hole.RightmostIdx + k) % HCount]);
			}
			for (int32 i = BridgeOuterIdx; i < MCount; ++i)
			{
				NextMerged.Add(Merged[i]);
			}

			Merged = MoveTemp(NextMerged);
		}
	}

	OutPolyVerts = MoveTemp(Merged);
	const int32 TotalV = OutPolyVerts.Num();
	if (TotalV < 3)
	{
		return;
	}

	// 4. 对合并后的简单多边形执行 Ear Clipping
	TArray<int32> Working;
	Working.Reserve(TotalV);
	for (int32 i = 0; i < TotalV; ++i)
	{
		Working.Add(i);
	}

	int32 GuardIters = TotalV * TotalV + 16;
	while (Working.Num() > 3 && GuardIters-- > 0)
	{
		const int32 M = Working.Num();
		bool bFoundEar = false;

		for (int32 i = 0; i < M && !bFoundEar; ++i)
		{
			const int32 Prev = Working[(i - 1 + M) % M];
			const int32 Curr = Working[i];
			const int32 Next = Working[(i + 1) % M];

			const FVector2D& A = OutPolyVerts[Prev];
			const FVector2D& B = OutPolyVerts[Curr];
			const FVector2D& C = OutPolyVerts[Next];

			// 必须为严格凸顶点
			if (FloorPolyUtil::Cross2D(A, B, C) <= 0.001f)
			{
				continue;
			}

			bool bIsEar = true;
			for (int32 j = 0; j < M; ++j)
			{
				const int32 TestIdx = Working[j];
				if (TestIdx == Prev || TestIdx == Curr || TestIdx == Next)
				{
					continue;
				}
				const FVector2D& P = OutPolyVerts[TestIdx];
				// 跳过桥接重合顶点
				if (P.Equals(A, 0.01f) || P.Equals(B, 0.01f) || P.Equals(C, 0.01f))
				{
					continue;
				}
				if (FloorPolyUtil::PointInTriangle2D(A, B, C, P))
				{
					bIsEar = false;
					break;
				}
			}

			if (bIsEar)
			{
				OutTriangles.Add(Prev);
				OutTriangles.Add(Curr);
				OutTriangles.Add(Next);
				Working.RemoveAt(i);
				bFoundEar = true;
			}
		}

		if (!bFoundEar)
		{
			// 清理共线退化顶点后再试
			bool bRemovedCollinear = false;
			for (int32 i = 0; i < Working.Num(); ++i)
			{
				const int32 M2 = Working.Num();
				const FVector2D& A = OutPolyVerts[Working[(i - 1 + M2) % M2]];
				const FVector2D& B = OutPolyVerts[Working[i]];
				const FVector2D& C = OutPolyVerts[Working[(i + 1) % M2]];
				if (FMath::Abs(FloorPolyUtil::Cross2D(A, B, C)) <= 0.01f)
				{
					Working.RemoveAt(i);
					bRemovedCollinear = true;
					break;
				}
			}
			if (!bRemovedCollinear)
			{
				// 兜底扇形三角化
				for (int32 i = 1; i < Working.Num() - 1; ++i)
				{
					OutTriangles.Add(Working[0]);
					OutTriangles.Add(Working[i]);
					OutTriangles.Add(Working[i + 1]);
				}
				break;
			}
		}
	}

	if (Working.Num() == 3)
	{
		OutTriangles.Add(Working[0]);
		OutTriangles.Add(Working[1]);
		OutTriangles.Add(Working[2]);
	}
}

void AWorldCreationFloorActor::RebuildMesh()
{
	if (!FloorMesh || FWorldCreationMeshBuilder::IsRebuildSuppressed())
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

	TArray<FVector2D> PolyVerts;
	TArray<int32> TopTris;
	bool bOuterIsCCW = true;
	TriangulateWithHoles(PolyVerts, TopTris, bOuterIsCCW);

	FWorldCreationMeshBuilder Builder;

	// 1. 顶面 & 底面（带洞单面网格 + 逐三角柱凸包碰撞，保证人物可从楼梯井穿行）
	TArray<TArray<FVector>> ConvexPrisms;
	for (int32 i = 0; i + 2 < TopTris.Num(); i += 3)
	{
		const FVector2D& VA = PolyVerts[TopTris[i]];
		const FVector2D& VB = PolyVerts[TopTris[i + 1]];
		const FVector2D& VC = PolyVerts[TopTris[i + 2]];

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

		if (bCreatePhysicsCollision && FMath::Abs(FloorPolyUtil::Cross2D(VA, VB, VC)) > 1.0f)
		{
			ConvexPrisms.Add({ TopA, TopB, TopC, BotA, BotB, BotC });
		}
	}

	// 辅助：沿环路生成侧面（bNormalToRightEdge = true 时法线沿 EdgeDir × Up）
	auto EmitRingSideWalls = [&](const TArray<FVector>& Ring, bool bFlipNormal)
	{
		const int32 Count = Ring.Num();
		for (int32 i = 0; i < Count; ++i)
		{
			const FVector& V1 = Ring[i];
			const FVector& V2 = Ring[(i + 1) % Count];

			FVector EdgeDir2D(V2.X - V1.X, V2.Y - V1.Y, 0.0f);
			const float EdgeLen = EdgeDir2D.Size();
			if (EdgeLen < 0.05f)
			{
				continue;
			}
			EdgeDir2D /= EdgeLen;

			FVector WorldNormal = FVector::CrossProduct(EdgeDir2D, FVector::UpVector).GetSafeNormal();
			if (bFlipNormal)
			{
				WorldNormal = -WorldNormal;
			}
			const FVector LocalNormal = ActorTransform.InverseTransformVectorNoScale(WorldNormal).GetSafeNormal();

			const FVector BL = WorldToLocal(V1.X, V1.Y, BotZ);
			const FVector BR = WorldToLocal(V2.X, V2.Y, BotZ);
			const FVector TR = WorldToLocal(V2.X, V2.Y, TopZ);
			const FVector TL = WorldToLocal(V1.X, V1.Y, TopZ);

			Builder.AddQuad(
				BL, BR, TR, TL,
				LocalNormal,
				FVector2D(0.0f, 0.0f),
				FVector2D(EdgeLen * UVScale, 0.0f),
				FVector2D(EdgeLen * UVScale, Thickness * UVScale),
				FVector2D(0.0f, Thickness * UVScale));
		}
	};

	// 2. 外边界侧面（CCW 时 EdgeDir × Up 朝外，CW 取反）
	EmitRingSideWalls(Vertices, !bOuterIsCCW);

	// 3. 每个洞口的内壁侧面（法线朝洞内）
	for (const FFloorHole& Hole : Holes)
	{
		if (Hole.Vertices.Num() < 3)
		{
			continue;
		}
		TArray<FVector2D> Hole2D;
		Hole2D.Reserve(Hole.Vertices.Num());
		for (const FVector& V : Hole.Vertices)
		{
			Hole2D.Add(FVector2D(V.X, V.Y));
		}
		const bool bHoleIsCCW = FloorPolyUtil::SignedArea2D(Hole2D) > 0.0f;
		// 若洞口为 CCW，洞内方向在左侧（即 -(EdgeDir × Up)）；若为 CW，洞内方向在右侧（EdgeDir × Up）
		EmitRingSideWalls(Hole.Vertices, bHoleIsCCW);
	}

	// Section is uploaded without collision; per-triangle convex prisms are applied in one physics update.
	Builder.ApplyToComponent(FloorMesh, false);

	FWorldCreationMeshBuilder::ApplyConvexCollision(FloorMesh, ConvexPrisms, bCreatePhysicsCollision);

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
