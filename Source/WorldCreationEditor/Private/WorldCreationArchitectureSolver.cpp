// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationArchitectureSolver.h"
#include "WorldCreationFloorActor.h"
#include "WorldCreationStairActor.h"
#include "WorldCreationRampActor.h"
#include "WorldCreationRailingActor.h"
#include "WorldCreationRoofActor.h"
#include "WorldCreationEditorMode.h"
#include "WorldCreationMeshBuilder.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "ScopedTransaction.h"

#define LOCTEXT_NAMESPACE "WorldCreationArchitectureSolver"

namespace ArchSolverUtil
{
	static bool SegmentIntersect2D(
		const FVector2D& A, const FVector2D& B,
		const FVector2D& C, const FVector2D& D,
		float& OutT, float& OutU, FVector2D& OutPoint)
	{
		const FVector2D R = B - A;
		const FVector2D S = D - C;
		const float RxS = R.X * S.Y - R.Y * S.X;
		if (FMath::Abs(RxS) < 1e-4f)
		{
			return false; // 平行或共线
		}
		const FVector2D QP = C - A;
		const float T = (QP.X * S.Y - QP.Y * S.X) / RxS;
		const float U = (QP.X * R.Y - QP.Y * R.X) / RxS;
		const float Margin = 0.005f;
		if (T > Margin && T < 1.0f - Margin && U > Margin && U < 1.0f - Margin)
		{
			OutT = T;
			OutU = U;
			OutPoint = A + R * T;
			return true;
		}
		return false;
	}

	static float SignedArea2D(const TArray<FVector>& Poly)
	{
		float Area = 0.0f;
		const int32 N = Poly.Num();
		for (int32 i = 0; i < N; ++i)
		{
			const FVector& A = Poly[i];
			const FVector& B = Poly[(i + 1) % N];
			Area += A.X * B.Y - B.X * A.Y;
		}
		return Area * 0.5f;
	}
}

// ============================================================================
// 1. 闭合墙体最小环路识别（Planar Half-Edge Face Extraction）
// ============================================================================

TArray<FWorldCreationRoomLoop> FWorldCreationArchitectureSolver::DetectClosedWallLoops(
	const TArray<AWorldCreationWallActor*>& Walls,
	float EndpointSnapTolerance,
	float MinRoomAreaCm2)
{
	TArray<FWorldCreationRoomLoop> Rooms;
	if (Walls.Num() < 1)
	{
		return Rooms;
	}

	// Step A: 合并相近墙体端点为图节点
	TArray<FVector> Nodes;
	auto GetOrAddNode = [&](const FVector& Pos) -> int32
	{
		for (int32 i = 0; i < Nodes.Num(); ++i)
		{
			if (FVector::Dist2D(Nodes[i], Pos) <= EndpointSnapTolerance)
			{
				return i;
			}
		}
		return Nodes.Add(Pos);
	};

	struct FHalfEdge
	{
		int32 From = INDEX_NONE;
		int32 To = INDEX_NONE;
		int32 Twin = INDEX_NONE;
		float Angle = 0.0f;
		float WallHeight = 300.0f;
		bool bVisited = false;
	};

	TArray<FHalfEdge> HalfEdges;
	TSet<uint64> SeenUndirectedEdges;

	for (AWorldCreationWallActor* Wall : Walls)
	{
		if (!Wall || !IsValid(Wall)) continue;
		const FWallParameters& P = Wall->GetWallParameters();
		if (Wall->GetWallLength() < 1.0f) continue;

		TArray<FVector> SamplePts;
		Wall->SampleCenterlinePoints(SamplePts);
		if (SamplePts.Num() < 2) continue;

		for (int32 s = 0; s < SamplePts.Num() - 1; ++s)
		{
			const int32 U = GetOrAddNode(SamplePts[s]);
			const int32 V = GetOrAddNode(SamplePts[s + 1]);
			if (U == V) continue;

			const uint64 EdgeKey = (static_cast<uint64>(FMath::Min(U, V)) << 32) | static_cast<uint32>(FMath::Max(U, V));
			if (SeenUndirectedEdges.Contains(EdgeKey))
			{
				continue;
			}
			SeenUndirectedEdges.Add(EdgeKey);

			const int32 E1Idx = HalfEdges.Num();
			const int32 E2Idx = E1Idx + 1;

			const FVector DirUV = Nodes[V] - Nodes[U];
			const FVector DirVU = -DirUV;

			FHalfEdge E1;
			E1.From = U; E1.To = V; E1.Twin = E2Idx;
			E1.Angle = FMath::Atan2(DirUV.Y, DirUV.X);
			E1.WallHeight = P.Height;

			FHalfEdge E2;
			E2.From = V; E2.To = U; E2.Twin = E1Idx;
			E2.Angle = FMath::Atan2(DirVU.Y, DirVU.X);
			E2.WallHeight = P.Height;

			HalfEdges.Add(E1);
			HalfEdges.Add(E2);
		}
	}

	const int32 NumNodes = Nodes.Num();
	if (NumNodes < 3 || HalfEdges.Num() < 6)
	{
		return Rooms;
	}

	// Step B: 每个节点的出边按极角逆时针排序
	TArray<TArray<int32>> Outgoing;
	Outgoing.SetNum(NumNodes);
	for (int32 e = 0; e < HalfEdges.Num(); ++e)
	{
		Outgoing[HalfEdges[e].From].Add(e);
	}
	for (int32 u = 0; u < NumNodes; ++u)
	{
		Outgoing[u].Sort([&](int32 A, int32 B) { return HalfEdges[A].Angle < HalfEdges[B].Angle; });
	}

	// Step C: 追踪每个最小面（在节点 v 处从反向边 twin 顺时针前移一条边 = 最左转，追踪出 CCW 有界内部房间）
	for (int32 StartEdge = 0; StartEdge < HalfEdges.Num(); ++StartEdge)
	{
		if (HalfEdges[StartEdge].bVisited)
		{
			continue;
		}

		TArray<int32> FaceEdges;
		int32 Curr = StartEdge;
		bool bClosed = false;
		const int32 MaxSteps = HalfEdges.Num() + 2;

		for (int32 Step = 0; Step < MaxSteps; ++Step)
		{
			if (HalfEdges[Curr].bVisited)
			{
				bClosed = (Curr == StartEdge);
				break;
			}
			HalfEdges[Curr].bVisited = true;
			FaceEdges.Add(Curr);

			const int32 V = HalfEdges[Curr].To;
			const int32 TwinIdx = HalfEdges[Curr].Twin;
			const TArray<int32>& OutV = Outgoing[V];
			if (OutV.Num() == 0)
			{
				break;
			}

			int32 PosInOut = OutV.IndexOfByKey(TwinIdx);
			if (PosInOut == INDEX_NONE)
			{
				break;
			}
			// CCW 列表中的前一个索引 = 顺时针紧邻边（从入边方向看是最急左转），围出 CCW 内部面
			const int32 NextIdxInOut = (PosInOut - 1 + OutV.Num()) % OutV.Num();
			Curr = OutV[NextIdxInOut];
			if (Curr == StartEdge)
			{
				bClosed = true;
				break;
			}
		}

		if (!bClosed || FaceEdges.Num() < 3)
		{
			continue;
		}

		FWorldCreationRoomLoop Loop;
		Loop.Vertices.Reserve(FaceEdges.Num());
		float HeightSum = 0.0f;
		float ZSum = 0.0f;

		// 剔除悬挂边（同一无向边一去一回）
		bool bHasRepeatedNode = false;
		TSet<int32> VisitedNodes;
		for (int32 EIdx : FaceEdges)
		{
			const int32 FromNode = HalfEdges[EIdx].From;
			if (VisitedNodes.Contains(FromNode))
			{
				bHasRepeatedNode = true;
				break;
			}
			VisitedNodes.Add(FromNode);
			Loop.Vertices.Add(Nodes[FromNode]);
			HeightSum += HalfEdges[EIdx].WallHeight;
			ZSum += Nodes[FromNode].Z;
		}

		if (bHasRepeatedNode || Loop.Vertices.Num() < 3)
		{
			continue;
		}

		const float SignedArea = ArchSolverUtil::SignedArea2D(Loop.Vertices);
		// 仅保留正面积（CCW 有界内部房间）；负面积为整栋建筑的外部无限面
		if (SignedArea >= MinRoomAreaCm2)
		{
			Loop.AreaCm2 = SignedArea;
			Loop.AverageWallHeight = HeightSum / static_cast<float>(FaceEdges.Num());
			Loop.BaseZ = ZSum / static_cast<float>(FaceEdges.Num());
			Rooms.Add(MoveTemp(Loop));
		}
	}

	return Rooms;
}

TArray<AWorldCreationFloorActor*> FWorldCreationArchitectureSolver::GenerateSlabsFromClosedWalls(
	UWorld* World,
	int32 FloorLevel,
	float WorkPlaneZ,
	float SlabThickness,
	UMaterialInterface* SlabMaterial,
	bool bIsCeiling,
	const TArray<AWorldCreationWallActor*>* OptionalWalls,
	FString* OutStatusMsg)
{
	TArray<AWorldCreationFloorActor*> Spawned;
	if (!World)
	{
		if (OutStatusMsg) *OutStatusMsg = TEXT("世界无效");
		return Spawned;
	}

	TArray<AWorldCreationWallActor*> CandidateWalls;
	if (OptionalWalls && OptionalWalls->Num() > 0)
	{
		CandidateWalls = *OptionalWalls;
	}
	else
	{
		for (TActorIterator<AWorldCreationWallActor> It(World); It; ++It)
		{
			AWorldCreationWallActor* W = *It;
			if (!W || !IsValid(W) || W->HasAnyFlags(RF_Transient) || W->IsTemporarilyHiddenInEditor()) continue;
			if (W->GetFloorLevel() == FloorLevel)
			{
				CandidateWalls.Add(W);
			}
		}
	}

	const TArray<FWorldCreationRoomLoop> Rooms = DetectClosedWallLoops(CandidateWalls);
	if (Rooms.Num() == 0)
	{
		if (OutStatusMsg) *OutStatusMsg = TEXT("当前楼层未检测到闭合墙体房间（请确认墙体首尾闭合）");
		return Spawned;
	}

	// 收集已有楼板用于防重复生成检测
	TArray<AWorldCreationFloorActor*> ExistingFloors;
	for (TActorIterator<AWorldCreationFloorActor> It(World); It; ++It)
	{
		if (AWorldCreationFloorActor* F = *It; F && IsValid(F) && !F->HasAnyFlags(RF_Transient))
		{
			ExistingFloors.Add(F);
		}
	}

	FScopedTransaction Transaction(bIsCeiling
		? LOCTEXT("GenCeilingFromWallsTx", "从闭合墙体一键生成天花板")
		: LOCTEXT("GenFloorFromWallsTx", "从闭合墙体一键生成地板"));

	const float SafeThickness = FMath::Max(SlabThickness, 1.0f);
	int32 SkippedExisting = 0;

	for (int32 i = 0; i < Rooms.Num(); ++i)
	{
		const FWorldCreationRoomLoop& Room = Rooms[i];
		const float TargetTopZ = bIsCeiling
			? (Room.BaseZ + Room.AverageWallHeight + SafeThickness)
			: Room.BaseZ;

		FVector Centroid = FVector::ZeroVector;
		for (const FVector& V : Room.Vertices)
		{
			Centroid += V;
		}
		Centroid /= static_cast<float>(Room.Vertices.Num());
		Centroid.Z = TargetTopZ;

		// 避免在同一位置与同一高度重复叠放楼板
		bool bAlreadyExists = false;
		for (AWorldCreationFloorActor* Existing : ExistingFloors)
		{
			const FVector ExistCenter = Existing->GetFloorCenter();
			const float ExistZ = Existing->GetFloorParameters().Height;
			if (FVector::Dist2D(ExistCenter, Centroid) < 40.0f && FMath::Abs(ExistZ - TargetTopZ) < 15.0f)
			{
				bAlreadyExists = true;
				break;
			}
		}
		if (bAlreadyExists)
		{
			++SkippedExisting;
			continue;
		}

		TArray<FVector> RoomVerts = Room.Vertices;
		for (FVector& V : RoomVerts)
		{
			V.Z = TargetTopZ;
		}

		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SpawnParams.ObjectFlags = RF_Transactional;

		AWorldCreationFloorActor* NewSlab = nullptr;
		{
			const FWorldCreationRebuildSuppressor SuppressRebuild;
			NewSlab = World->SpawnActor<AWorldCreationFloorActor>(
				AWorldCreationFloorActor::StaticClass(), FTransform(Centroid), SpawnParams);
			if (NewSlab)
			{
				NewSlab->Modify();
				FFloorParameters Params;
				Params.Thickness = SafeThickness;
				Params.Height = TargetTopZ;
				Params.FloorMaterial = SlabMaterial;
				Params.FloorLevel = FloorLevel;
				NewSlab->SetFloorGeometry(Params, RoomVerts);
				NewSlab->SetActorLabel(FString::Printf(TEXT("%s_%dF_%d"),
					bIsCeiling ? TEXT("Ceiling") : TEXT("RoomFloor"),
					FloorLevel >= 0 ? (FloorLevel + 1) : FloorLevel,
					Spawned.Num() + 1));
			}
		}
		if (NewSlab)
		{
			UWorldCreationEditorMode::RebuildBuildActorMesh(NewSlab);
			Spawned.Add(NewSlab);
		}
	}

	if (OutStatusMsg)
	{
		if (Spawned.Num() > 0)
		{
			*OutStatusMsg = FString::Printf(TEXT("已从闭合墙体生成 %d 块%s（跳过已存在 %d 块）"),
				Spawned.Num(), bIsCeiling ? TEXT("天花板") : TEXT("地板"), SkippedExisting);
		}
		else
		{
			*OutStatusMsg = FString::Printf(TEXT("检测到 %d 个房间，但对应%s均已存在"),
				Rooms.Num(), bIsCeiling ? TEXT("天花板") : TEXT("地板"));
		}
	}

	return Spawned;
}

// ============================================================================
// 2. T 字 / 十字路口墙体吸附与自动打断
// ============================================================================

bool FWorldCreationArchitectureSolver::FindSnapPointOnWallSegment(
	UWorld* World,
	int32 FloorLevel,
	const FVector& RawPos,
	float SnapThreshold,
	FVector& OutSnapPos,
	AWorldCreationWallActor*& OutTargetWall,
	float EndpointExclusionMargin)
{
	OutTargetWall = nullptr;
	if (!World)
	{
		return false;
	}

	float BestDist = SnapThreshold;
	bool bFound = false;

	for (TActorIterator<AWorldCreationWallActor> It(World); It; ++It)
	{
		AWorldCreationWallActor* Wall = *It;
		if (!Wall || !IsValid(Wall) || Wall->HasAnyFlags(RF_Transient) || Wall->IsTemporarilyHiddenInEditor())
		{
			continue;
		}
		const FWallParameters& P = Wall->GetWallParameters();
		if (P.FloorLevel != FloorLevel || Wall->IsCurvedWall())
		{
			continue;
		}

		const FVector2D A(P.StartPoint.X, P.StartPoint.Y);
		const FVector2D B(P.EndPoint.X, P.EndPoint.Y);
		const FVector2D AB = B - A;
		const float Len = AB.Size();
		if (Len < EndpointExclusionMargin * 2.0f + 5.0f)
		{
			continue;
		}

		const FVector2D Q(RawPos.X, RawPos.Y);
		const float ProjDist = FVector2D::DotProduct(Q - A, AB / Len);
		if (ProjDist <= EndpointExclusionMargin || ProjDist >= Len - EndpointExclusionMargin)
		{
			continue; // 靠近端点交给锚点吸附处理
		}

		const FVector2D Closest2D = A + (AB / Len) * ProjDist;
		const float Dist = FVector2D::Distance(Q, Closest2D);
		if (Dist < BestDist)
		{
			BestDist = Dist;
			OutSnapPos = FVector(Closest2D.X, Closest2D.Y, P.StartPoint.Z);
			OutTargetWall = Wall;
			bFound = true;
		}
	}

	return bFound;
}

bool FWorldCreationArchitectureSolver::SplitWallAtPoint(
	UWorld* World,
	AWorldCreationWallActor* TargetWall,
	const FVector& SplitPoint,
	AWorldCreationWallActor*& OutFirstHalf,
	AWorldCreationWallActor*& OutSecondHalf)
{
	OutFirstHalf = nullptr;
	OutSecondHalf = nullptr;
	if (!World || !TargetWall || !IsValid(TargetWall) || TargetWall->IsCurvedWall())
	{
		return false;
	}

	const FWallParameters OrigParams = TargetWall->GetWallParameters();
	const float TotalLen = TargetWall->GetWallLength();
	if (TotalLen < 20.0f)
	{
		return false;
	}

	const FVector Dir2D = TargetWall->GetWallDirection();
	const FVector Delta = SplitPoint - OrigParams.StartPoint;
	const float SplitDist = FVector::DotProduct(FVector(Delta.X, Delta.Y, 0.0f), Dir2D);

	// 仅在严格内部打断，避免生成过短碎片墙
	if (SplitDist < 10.0f || SplitDist > TotalLen - 10.0f)
	{
		return false;
	}

	const FVector ExactSplit(
		OrigParams.StartPoint.X + Dir2D.X * SplitDist,
		OrigParams.StartPoint.Y + Dir2D.Y * SplitDist,
		OrigParams.StartPoint.Z);

	const TArray<FWallOpening> OrigOpenings = TargetWall->GetOpenings();
	const FString OrigLabel = TargetWall->GetActorLabel();

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParams.ObjectFlags = RF_Transactional;

	// 生成第一段 (Start -> ExactSplit)
	FWallParameters Params1 = OrigParams;
	Params1.EndPoint = ExactSplit;
	Params1.StartMiterAngle = 0.0f;
	Params1.EndMiterAngle = 0.0f;

	// 生成第二段 (ExactSplit -> End)
	FWallParameters Params2 = OrigParams;
	Params2.StartPoint = ExactSplit;
	Params2.StartMiterAngle = 0.0f;
	Params2.EndMiterAngle = 0.0f;

	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		OutFirstHalf = World->SpawnActor<AWorldCreationWallActor>(ExactSplit, FRotator::ZeroRotator, SpawnParams);
		OutSecondHalf = World->SpawnActor<AWorldCreationWallActor>(ExactSplit, FRotator::ZeroRotator, SpawnParams);

		if (!OutFirstHalf || !OutSecondHalf)
		{
			if (OutFirstHalf) World->EditorDestroyActor(OutFirstHalf, true);
			if (OutSecondHalf) World->EditorDestroyActor(OutSecondHalf, true);
			OutFirstHalf = nullptr;
			OutSecondHalf = nullptr;
			return false;
		}

		OutFirstHalf->Modify();
		OutSecondHalf->Modify();
		OutFirstHalf->SetWallParameters(Params1);
		OutSecondHalf->SetWallParameters(Params2);
		OutFirstHalf->SetActorLabel(OrigLabel + TEXT("_A"));
		OutSecondHalf->SetActorLabel(OrigLabel + TEXT("_B"));

		// 按沿墙距离自动迁移原有门洞
		for (const FWallOpening& Op : OrigOpenings)
		{
			if (Op.Position < SplitDist)
			{
				OutFirstHalf->AddOpening(Op);
			}
			else
			{
				FWallOpening Shifted = Op;
				Shifted.Position -= SplitDist;
				OutSecondHalf->AddOpening(Shifted);
			}
		}
	}

	// 事务安全删除原整墙
	TargetWall->Modify();
	World->EditorDestroyActor(TargetWall, true);

	TArray<AWorldCreationWallActor*> Halves;
	Halves.Add(OutFirstHalf);
	Halves.Add(OutSecondHalf);
	AWorldCreationWallActor::UpdateWallsAndNeighborsBatch(Halves, World);
	return true;
}

TArray<AWorldCreationWallActor*> FWorldCreationArchitectureSolver::SpawnWallWithAutoSplit(
	UWorld* World,
	const FWallParameters& NewWallParams,
	bool bEnableAutoSplit,
	const FString& LabelPrefix)
{
	TArray<AWorldCreationWallActor*> ResultWalls;
	if (!World)
	{
		return ResultWalls;
	}

	const float TotalNewLen = FVector::Dist2D(NewWallParams.StartPoint, NewWallParams.EndPoint);
	if (TotalNewLen < 1.0f)
	{
		return ResultWalls;
	}

	TArray<float> SplitTs;
	SplitTs.Add(0.0f);
	SplitTs.Add(1.0f);

	const bool bEffectiveAutoSplit = bEnableAutoSplit && !(NewWallParams.bIsCurved && FMath::Abs(NewWallParams.CurveArcOffset) > 1.0f);
	if (bEffectiveAutoSplit)
	{
		// 1. 收集同层已有墙体快照（防止迭代期间增删 Actor 失效）
		TArray<AWorldCreationWallActor*> ExistingWalls;
		for (TActorIterator<AWorldCreationWallActor> It(World); It; ++It)
		{
			AWorldCreationWallActor* W = *It;
			if (!W || !IsValid(W) || W->HasAnyFlags(RF_Transient) || W->IsTemporarilyHiddenInEditor() || W->IsCurvedWall()) continue;
			if (W->GetFloorLevel() == NewWallParams.FloorLevel)
			{
				ExistingWalls.Add(W);
			}
		}

		// 2. 检测新墙起/终点落在已有墙体中段（T 字路口打断）与新墙穿越已有墙体（十字交叉打断）
		struct FPendingWallSplit
		{
			TWeakObjectPtr<AWorldCreationWallActor> Wall;
			TArray<FVector> SplitPoints;
		};
		TArray<FPendingWallSplit> PendingSplits;

		auto RecordSplit = [&](AWorldCreationWallActor* Wall, const FVector& Pt)
		{
			for (FPendingWallSplit& Item : PendingSplits)
			{
				if (Item.Wall.Get() == Wall)
				{
					bool bDup = false;
					for (const FVector& ExistingPt : Item.SplitPoints)
					{
						if (FVector::Dist2D(ExistingPt, Pt) < 10.0f) { bDup = true; break; }
					}
					if (!bDup) Item.SplitPoints.Add(Pt);
					return;
				}
			}
			FPendingWallSplit NewItem;
			NewItem.Wall = Wall;
			NewItem.SplitPoints.Add(Pt);
			PendingSplits.Add(MoveTemp(NewItem));
		};

		const FVector2D NA(NewWallParams.StartPoint.X, NewWallParams.StartPoint.Y);
		const FVector2D NB(NewWallParams.EndPoint.X, NewWallParams.EndPoint.Y);

		for (AWorldCreationWallActor* Wall : ExistingWalls)
		{
			const FWallParameters& EP = Wall->GetWallParameters();
			const FVector2D EA(EP.StartPoint.X, EP.StartPoint.Y);
			const FVector2D EB(EP.EndPoint.X, EP.EndPoint.Y);
			const FVector2D EDir = EB - EA;
			const float ELen = EDir.Size();
			if (ELen < 20.0f) continue;

			// 检查 T 字路口：新墙起点或终点靠近该墙中段
			auto CheckPointOnWall = [&](const FVector& Pt)
			{
				const FVector2D Q(Pt.X, Pt.Y);
				const float Proj = FVector2D::DotProduct(Q - EA, EDir / ELen);
				if (Proj > 10.0f && Proj < ELen - 10.0f)
				{
					const FVector2D Closest = EA + (EDir / ELen) * Proj;
					if (FVector2D::Distance(Q, Closest) < FMath::Max(EP.Thickness, 15.0f))
					{
						RecordSplit(Wall, FVector(Closest.X, Closest.Y, EP.StartPoint.Z));
					}
				}
			};
			CheckPointOnWall(NewWallParams.StartPoint);
			CheckPointOnWall(NewWallParams.EndPoint);

			// 检查十字路口：线段严格相交
			float T = 0.0f, U = 0.0f;
			FVector2D CrossPt;
			if (ArchSolverUtil::SegmentIntersect2D(NA, NB, EA, EB, T, U, CrossPt))
			{
				SplitTs.Add(T);
				RecordSplit(Wall, FVector(CrossPt.X, CrossPt.Y, EP.StartPoint.Z));
			}
		}

		// 执行已有墙体的逐点打断
		for (const FPendingWallSplit& Item : PendingSplits)
		{
			AWorldCreationWallActor* CurrWall = Item.Wall.Get();
			if (!CurrWall || !IsValid(CurrWall)) continue;

			// 按距起始点距离排序，顺序切割
			const FVector WallStart = CurrWall->GetWallParameters().StartPoint;
			const FVector WallDir = CurrWall->GetWallDirection();
			TArray<FVector> SortedPts = Item.SplitPoints;
			SortedPts.Sort([&](const FVector& A, const FVector& B)
			{
				return FVector::DotProduct(A - WallStart, WallDir) < FVector::DotProduct(B - WallStart, WallDir);
			});

			for (const FVector& Pt : SortedPts)
			{
				AWorldCreationWallActor* Half1 = nullptr;
				AWorldCreationWallActor* Half2 = nullptr;
				if (SplitWallAtPoint(World, CurrWall, Pt, Half1, Half2))
				{
					// 下一个更远的切点落在后半段 Half2 上
					CurrWall = Half2;
				}
			}
		}
	}

	// 按参数 t 排序并去重，逐段生成新墙体
	SplitTs.Sort();
	TArray<float> CleanTs;
	for (float T : SplitTs)
	{
		if (CleanTs.Num() == 0 || (T - CleanTs.Last()) * TotalNewLen >= 10.0f)
		{
			CleanTs.Add(T);
		}
	}
	if (CleanTs.Num() < 2)
	{
		CleanTs = { 0.0f, 1.0f };
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParams.ObjectFlags = RF_Transactional;

	for (int32 i = 0; i < CleanTs.Num() - 1; ++i)
	{
		FWallParameters SegParams = NewWallParams;
		SegParams.StartPoint = FMath::Lerp(NewWallParams.StartPoint, NewWallParams.EndPoint, CleanTs[i]);
		SegParams.EndPoint = FMath::Lerp(NewWallParams.StartPoint, NewWallParams.EndPoint, CleanTs[i + 1]);
		if (FVector::Dist2D(SegParams.StartPoint, SegParams.EndPoint) < 5.0f)
		{
			continue;
		}

		FVector Center = (SegParams.StartPoint + SegParams.EndPoint) * 0.5f;
		Center.Z = SegParams.StartPoint.Z + SegParams.Height * 0.5f;

		AWorldCreationWallActor* SegWall = nullptr;
		{
			const FWorldCreationRebuildSuppressor SuppressRebuild;
			SegWall = World->SpawnActor<AWorldCreationWallActor>(Center, FRotator::ZeroRotator, SpawnParams);
			if (SegWall)
			{
				SegWall->Modify();
				SegWall->SetWallParameters(SegParams);
				SegWall->SetActorLabel(CleanTs.Num() > 2
					? FString::Printf(TEXT("%s_%d"), *LabelPrefix, i + 1)
					: LabelPrefix);
			}
		}
		if (SegWall)
		{
			ResultWalls.Add(SegWall);
		}
	}

	// 更新所有新墙段及其邻居斜切（统一快照一次更新，并完成延迟的首次网格重建）
	if (ResultWalls.Num() > 0)
	{
		AWorldCreationWallActor::UpdateWallsAndNeighborsBatch(ResultWalls, World);
	}

	return ResultWalls;
}

// ============================================================================
// 3. 楼梯 / 坡道自动对上层楼板挖楼梯井洞口
// ============================================================================

AWorldCreationFloorActor* FWorldCreationArchitectureSolver::CutStairwellHoleForActor(
	UWorld* World,
	AActor* StairOrRampActor,
	float MarginCm,
	FString* OutStatusMsg)
{
	if (!World || !StairOrRampActor || !IsValid(StairOrRampActor))
	{
		if (OutStatusMsg) *OutStatusMsg = TEXT("请先选中一个楼梯或坡道构件");
		return nullptr;
	}

	FVector StartPt = FVector::ZeroVector;
	FVector EndPt = FVector::ZeroVector;
	float Width = 120.0f;
	float TopZ = 0.0f;
	float BaseZ = 0.0f;

	if (AWorldCreationStairActor* Stair = Cast<AWorldCreationStairActor>(StairOrRampActor))
	{
		const FStairParameters& P = Stair->GetStairParameters();
		StartPt = P.StartPoint;
		EndPt = P.EndPoint;
		Width = P.Width;
		BaseZ = P.StartPoint.Z;
		TopZ = P.StartPoint.Z + P.TotalHeight;
	}
	else if (AWorldCreationRampActor* Ramp = Cast<AWorldCreationRampActor>(StairOrRampActor))
	{
		const FRampParameters& P = Ramp->GetRampParameters();
		StartPt = P.StartPoint;
		EndPt = P.EndPoint;
		Width = P.Width;
		BaseZ = P.StartPoint.Z + FMath::Min(P.StartHeight, P.EndHeight);
		TopZ = P.StartPoint.Z + FMath::Max(P.StartHeight, P.EndHeight);
	}
	else
	{
		if (OutStatusMsg) *OutStatusMsg = TEXT("该功能仅支持选中的楼梯或坡道构件");
		return nullptr;
	}

	const FVector Dir2D = (EndPt - StartPt).GetSafeNormal2D();
	if (Dir2D.IsNearlyZero())
	{
		if (OutStatusMsg) *OutStatusMsg = TEXT("楼梯/坡道水平长度过短");
		return nullptr;
	}

	const FVector Right2D = FVector::CrossProduct(FVector::UpVector, Dir2D).GetSafeNormal();
	const float HalfW = Width * 0.5f + MarginCm;
	const FVector Center2D((StartPt.X + EndPt.X) * 0.5f, (StartPt.Y + EndPt.Y) * 0.5f, 0.0f);

	// 查找覆盖该楼梯上方的最近楼板
	AWorldCreationFloorActor* BestFloor = nullptr;
	float BestZDiff = BIG_NUMBER;

	for (TActorIterator<AWorldCreationFloorActor> It(World); It; ++It)
	{
		AWorldCreationFloorActor* Floor = *It;
		if (!Floor || !IsValid(Floor) || Floor->HasAnyFlags(RF_Transient)) continue;

		const float FloorTopZ = Floor->GetFloorParameters().Height;
		// 目标楼板高度应高于楼梯起点且接近楼梯顶部（容差覆盖常见层高与楼板厚度）
		if (FloorTopZ > BaseZ + 30.0f && FloorTopZ <= TopZ + 200.0f)
		{
			if (Floor->ContainsPoint2D(FVector2D(Center2D.X, Center2D.Y)) ||
				Floor->ContainsPoint2D(FVector2D(EndPt.X, EndPt.Y)))
			{
				const float ZDiff = FMath::Abs(FloorTopZ - TopZ);
				if (ZDiff < BestZDiff)
				{
					BestZDiff = ZDiff;
					BestFloor = Floor;
				}
			}
		}
	}

	if (!BestFloor)
	{
		if (OutStatusMsg) *OutStatusMsg = TEXT("未在楼梯/坡道上方找到覆盖的楼板（请先绘制或生成上层楼板）");
		return nullptr;
	}

	const float HoleZ = BestFloor->GetFloorParameters().Height;
	TArray<FVector> HoleVerts;

	if (const AWorldCreationStairActor* Stair = Cast<AWorldCreationStairActor>(StairOrRampActor))
	{
		// 使用楼梯精确形态投影多边形（直跑矩形 / L型6边形 / U型全包围 / 旋转楼梯外接圆多边形）
		Stair->GetWorldFootprintPolygon(HoleVerts, MarginCm);
		for (FVector& V : HoleVerts)
		{
			V.Z = HoleZ;
		}
	}

	if (HoleVerts.Num() < 3)
	{
		const FVector S = StartPt - Dir2D * MarginCm;
		const FVector E = EndPt + Dir2D * MarginCm;
		HoleVerts = {
			FVector(S.X - Right2D.X * HalfW, S.Y - Right2D.Y * HalfW, HoleZ),
			FVector(E.X - Right2D.X * HalfW, E.Y - Right2D.Y * HalfW, HoleZ),
			FVector(E.X + Right2D.X * HalfW, E.Y + Right2D.Y * HalfW, HoleZ),
			FVector(S.X + Right2D.X * HalfW, S.Y + Right2D.Y * HalfW, HoleZ)
		};
	}

	FScopedTransaction Transaction(LOCTEXT("CutStairwellHoleTx", "按楼梯自动开楼板楼梯井洞口"));
	BestFloor->Modify();
	BestFloor->AddHole(HoleVerts);

	if (OutStatusMsg)
	{
		*OutStatusMsg = FString::Printf(TEXT("已在上层楼板 %s 中挖出楼梯井洞口（%d 边形）"), *BestFloor->GetActorLabel(), HoleVerts.Num());
	}
	return BestFloor;
}

// ============================================================================
// 4. 一键沿楼梯 / 坡道 / 楼板边缘自动生成护栏
// ============================================================================

TArray<AWorldCreationRailingActor*> FWorldCreationArchitectureSolver::GenerateRailingsForStairOrRamp(
	UWorld* World,
	AActor* StairOrRampActor,
	float RailingHeight,
	UMaterialInterface* RailingMaterial,
	FString* OutStatusMsg)
{
	TArray<AWorldCreationRailingActor*> Result;
	if (!World || !StairOrRampActor || !IsValid(StairOrRampActor))
	{
		if (OutStatusMsg) *OutStatusMsg = TEXT("请先选中一个楼梯或坡道构件");
		return Result;
	}

	FVector StartPt = FVector::ZeroVector;
	FVector EndPt = FVector::ZeroVector;
	float Width = 120.0f;
	float StartZOff = 0.0f;
	float EndZOff = 0.0f;
	int32 FloorLvl = 0;

	if (const AWorldCreationStairActor* Stair = Cast<AWorldCreationStairActor>(StairOrRampActor))
	{
		const FStairParameters& P = Stair->GetStairParameters();
		StartPt = P.StartPoint;
		EndPt = P.EndPoint;
		Width = P.Width;
		StartZOff = 0.0f;
		EndZOff = P.TotalHeight;
		FloorLvl = P.FloorLevel;
	}
	else if (const AWorldCreationRampActor* Ramp = Cast<AWorldCreationRampActor>(StairOrRampActor))
	{
		const FRampParameters& P = Ramp->GetRampParameters();
		StartPt = P.StartPoint;
		EndPt = P.EndPoint;
		Width = P.Width;
		StartZOff = P.StartHeight;
		EndZOff = P.EndHeight;
		FloorLvl = P.FloorLevel;
	}
	else
	{
		if (OutStatusMsg) *OutStatusMsg = TEXT("该功能仅支持选中的楼梯或坡道构件");
		return Result;
	}

	// 若为楼梯，直接按其形态（直跑 / L型 / U型 / 旋转）获取完整多段 3D 护栏路径
	if (const AWorldCreationStairActor* Stair = Cast<AWorldCreationStairActor>(StairOrRampActor))
	{
		TArray<TPair<FVector, FVector>> Segments;
		Stair->GetWorldRailingSegments(Segments);
		if (Segments.Num() == 0)
		{
			if (OutStatusMsg) *OutStatusMsg = TEXT("楼梯尺寸过短，无法生成护栏");
			return Result;
		}

		FScopedTransaction Transaction(LOCTEXT("GenStairMultiRailingsTx", "沿楼梯形态生成连续护栏"));
		const int32 StairFloor = Stair->GetFloorLevel();

		for (int32 i = 0; i < Segments.Num(); ++i)
		{
			const FVector& A = Segments[i].Key;
			const FVector& B = Segments[i].Value;
			const float BaseZ = FMath::Min(A.Z, B.Z);

			FRailingParameters RP;
			RP.StartPoint = FVector(A.X, A.Y, BaseZ);
			RP.EndPoint = FVector(B.X, B.Y, BaseZ);
			RP.StartZOffset = A.Z - BaseZ;
			RP.EndZOffset = B.Z - BaseZ;
			RP.RailingHeight = FMath::Max(20.0f, RailingHeight);
			RP.RailingMaterial = RailingMaterial;
			RP.FloorLevel = StairFloor;

			FActorSpawnParameters SpawnParams;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			SpawnParams.ObjectFlags = RF_Transactional;
			AWorldCreationRailingActor* Railing = nullptr;
			{
				const FWorldCreationRebuildSuppressor SuppressRebuild;
				Railing = World->SpawnActor<AWorldCreationRailingActor>(
					AWorldCreationRailingActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
				if (Railing)
				{
					Railing->Modify();
					Railing->SetRailingParameters(RP);
					Railing->SetActorLabel(FString::Printf(TEXT("Railing_%s_%d"), *StairOrRampActor->GetActorLabel(), i + 1));
				}
			}
			if (Railing)
			{
				UWorldCreationEditorMode::RebuildBuildActorMesh(Railing);
				Result.Add(Railing);
			}
		}

		if (OutStatusMsg)
		{
			*OutStatusMsg = FString::Printf(TEXT("已沿 %s 生成 %d 段连续护栏"), *StairOrRampActor->GetActorLabel(), Result.Num());
		}
		return Result;
	}

	const FVector Dir2D = (EndPt - StartPt).GetSafeNormal2D();
	if (Dir2D.IsNearlyZero())
	{
		if (OutStatusMsg) *OutStatusMsg = TEXT("楼梯/坡道水平长度过短，无法生成护栏");
		return Result;
	}

	const FVector Right2D = FVector::CrossProduct(FVector::UpVector, Dir2D).GetSafeNormal();
	const float InsetOffset = FMath::Max(1.0f, Width * 0.5f - 4.0f);

	FScopedTransaction Transaction(LOCTEXT("GenStairRailingsTx", "沿楼梯/坡道生成两侧护栏"));

	const float Sides[2] = { -1.0f, 1.0f };
	const TCHAR* SideNames[2] = { TEXT("L"), TEXT("R") };

	for (int32 s = 0; s < 2; ++s)
	{
		const FVector Offset = Right2D * (Sides[s] * InsetOffset);
		FRailingParameters RP;
		RP.StartPoint = FVector(StartPt.X + Offset.X, StartPt.Y + Offset.Y, StartPt.Z);
		RP.EndPoint = FVector(EndPt.X + Offset.X, EndPt.Y + Offset.Y, StartPt.Z);
		RP.StartZOffset = StartZOff;
		RP.EndZOffset = EndZOff;
		RP.RailingHeight = FMath::Max(20.0f, RailingHeight);
		RP.RailingMaterial = RailingMaterial;
		RP.FloorLevel = FloorLvl;

		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SpawnParams.ObjectFlags = RF_Transactional;
		AWorldCreationRailingActor* Railing = nullptr;
		{
			const FWorldCreationRebuildSuppressor SuppressRebuild;
			Railing = World->SpawnActor<AWorldCreationRailingActor>(
				AWorldCreationRailingActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
			if (Railing)
			{
				Railing->Modify();
				Railing->SetRailingParameters(RP);
				Railing->SetActorLabel(FString::Printf(TEXT("Railing_%s_%s"), *StairOrRampActor->GetActorLabel(), SideNames[s]));
			}
		}
		if (Railing)
		{
			UWorldCreationEditorMode::RebuildBuildActorMesh(Railing);
			Result.Add(Railing);
		}
	}

	if (OutStatusMsg)
	{
		*OutStatusMsg = FString::Printf(TEXT("已沿 %s 生成两侧斜向护栏（共 %d 段）"), *StairOrRampActor->GetActorLabel(), Result.Num());
	}
	return Result;
}

TArray<AWorldCreationRailingActor*> FWorldCreationArchitectureSolver::GenerateRailingsForFloor(
	UWorld* World,
	AWorldCreationFloorActor* FloorActor,
	float RailingHeight,
	UMaterialInterface* RailingMaterial,
	bool bOnlyHoles,
	FString* OutStatusMsg)
{
	TArray<AWorldCreationRailingActor*> Result;
	if (!World || !FloorActor || !IsValid(FloorActor))
	{
		if (OutStatusMsg) *OutStatusMsg = TEXT("请先选中一个楼板构件");
		return Result;
	}

	const FFloorParameters& FP = FloorActor->GetFloorParameters();
	const float TopZ = FP.Height;
	const int32 FloorLvl = FP.FloorLevel;

	// 收集需要生成护栏的多边形环
	TArray<TArray<FVector>> LoopsToGuard;
	if (bOnlyHoles)
	{
		for (const FFloorHole& Hole : FloorActor->GetHoles())
		{
			if (Hole.Vertices.Num() >= 3)
			{
				LoopsToGuard.Add(Hole.Vertices);
			}
		}
		if (LoopsToGuard.Num() == 0)
		{
			if (OutStatusMsg) *OutStatusMsg = TEXT("当前楼板没有洞口可生成护栏");
			return Result;
		}
	}
	else
	{
		const TArray<FVector>& OuterVerts = FloorActor->GetVertices();
		if (OuterVerts.Num() >= 3)
		{
			LoopsToGuard.Add(OuterVerts);
		}
	}

	// 收集已有同层墙体和护栏线段，避免在已有墙或护栏的位置重复生成
	TArray<TPair<FVector2D, FVector2D>> ExistingBarriers;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Act = *It;
		if (!Act || !IsValid(Act) || Act->HasAnyFlags(RF_Transient)) continue;
		if (const AWorldCreationWallActor* W = Cast<AWorldCreationWallActor>(Act))
		{
			const FWallParameters& WP = W->GetWallParameters();
			if (FMath::Abs(WP.StartPoint.Z - TopZ) < 80.0f)
			{
				ExistingBarriers.Emplace(FVector2D(WP.StartPoint.X, WP.StartPoint.Y), FVector2D(WP.EndPoint.X, WP.EndPoint.Y));
			}
		}
		else if (const AWorldCreationRailingActor* R = Cast<AWorldCreationRailingActor>(Act))
		{
			const FRailingParameters& RP = R->GetRailingParameters();
			if (FMath::Abs(RP.StartPoint.Z + RP.StartZOffset - TopZ) < 60.0f)
			{
				ExistingBarriers.Emplace(FVector2D(RP.StartPoint.X, RP.StartPoint.Y), FVector2D(RP.EndPoint.X, RP.EndPoint.Y));
			}
		}
	}

	auto IsEdgeCovered = [&ExistingBarriers](const FVector2D& A, const FVector2D& B) -> bool
	{
		const FVector2D Mid = (A + B) * 0.5f;
		const FVector2D EdgeDir = (B - A).GetSafeNormal();
		for (const auto& Seg : ExistingBarriers)
		{
			const FVector2D SegDir = (Seg.Value - Seg.Key).GetSafeNormal();
			if (FMath::Abs(FVector2D::DotProduct(EdgeDir, SegDir)) < 0.85f) continue;

			const FVector2D AB = Seg.Value - Seg.Key;
			const float LenSq = AB.SizeSquared();
			if (LenSq < 1.0f) continue;
			const float T = FMath::Clamp(FVector2D::DotProduct(Mid - Seg.Key, AB) / LenSq, 0.0f, 1.0f);
			const FVector2D Closest = Seg.Key + AB * T;
			if (FVector2D::Distance(Mid, Closest) < 35.0f)
			{
				return true;
			}
		}
		return false;
	};

	FScopedTransaction Transaction(bOnlyHoles
		? LOCTEXT("GenHoleRailingsTx", "沿楼板洞口生成护栏")
		: LOCTEXT("GenFloorEdgeRailingsTx", "沿楼板边缘生成护栏"));

	int32 EdgeCounter = 0;
	for (const TArray<FVector>& Loop : LoopsToGuard)
	{
		const int32 N = Loop.Num();
		for (int32 i = 0; i < N; ++i)
		{
			const FVector& VA = Loop[i];
			const FVector& VB = Loop[(i + 1) % N];
			const FVector2D A2D(VA.X, VA.Y);
			const FVector2D B2D(VB.X, VB.Y);
			if (FVector2D::Distance(A2D, B2D) < 15.0f) continue;
			if (IsEdgeCovered(A2D, B2D)) continue;

			FRailingParameters RP;
			RP.StartPoint = FVector(VA.X, VA.Y, TopZ);
			RP.EndPoint = FVector(VB.X, VB.Y, TopZ);
			RP.StartZOffset = 0.0f;
			RP.EndZOffset = 0.0f;
			RP.RailingHeight = FMath::Max(20.0f, RailingHeight);
			RP.RailingMaterial = RailingMaterial;
			RP.FloorLevel = FloorLvl;

			FActorSpawnParameters SpawnParams;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AWorldCreationRailingActor* Railing = nullptr;
			{
				const FWorldCreationRebuildSuppressor SuppressRebuild;
				Railing = World->SpawnActor<AWorldCreationRailingActor>(
					AWorldCreationRailingActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
				if (Railing)
				{
					Railing->Modify();
					Railing->SetRailingParameters(RP);
					EdgeCounter++;
					Railing->SetActorLabel(FString::Printf(TEXT("Railing_%s_%d"), *FloorActor->GetActorLabel(), EdgeCounter));
				}
			}
			if (Railing)
			{
				UWorldCreationEditorMode::RebuildBuildActorMesh(Railing);
				Result.Add(Railing);
			}
		}
	}

	if (OutStatusMsg)
	{
		if (Result.Num() > 0)
		{
			*OutStatusMsg = FString::Printf(TEXT("已沿 %s 生成 %d 段护栏（已自动跳过已有墙体/护栏边）"), *FloorActor->GetActorLabel(), Result.Num());
		}
		else
		{
			*OutStatusMsg = TEXT("所有边缘均已有墙体或护栏覆盖，未新增护栏");
		}
	}
	return Result;
}

// ============================================================================
// 5. 闭合墙体一键生屋顶 & 墙体山墙无缝贴合屋顶
// ============================================================================

TArray<AWorldCreationRoofActor*> FWorldCreationArchitectureSolver::GenerateRoofsFromClosedWalls(
	UWorld* World,
	int32 FloorLevel,
	float WorkPlaneZ,
	const FRoofParameters& TemplateParams,
	bool bAutoFitWalls,
	const TArray<AWorldCreationWallActor*>* OptionalWalls,
	FString* OutStatusMsg)
{
	TArray<AWorldCreationRoofActor*> Spawned;
	if (!World)
	{
		if (OutStatusMsg) *OutStatusMsg = TEXT("世界无效");
		return Spawned;
	}

	TArray<AWorldCreationWallActor*> CandidateWalls;
	if (OptionalWalls && OptionalWalls->Num() > 0)
	{
		CandidateWalls = *OptionalWalls;
	}
	else
	{
		for (TActorIterator<AWorldCreationWallActor> It(World); It; ++It)
		{
			AWorldCreationWallActor* W = *It;
			if (!W || !IsValid(W) || W->HasAnyFlags(RF_Transient) || W->IsTemporarilyHiddenInEditor()) continue;
			if (W->GetFloorLevel() == FloorLevel)
			{
				CandidateWalls.Add(W);
			}
		}
	}

	const TArray<FWorldCreationRoomLoop> Rooms = DetectClosedWallLoops(CandidateWalls);
	if (Rooms.Num() == 0)
	{
		if (OutStatusMsg) *OutStatusMsg = TEXT("当前楼层未检测到闭合墙体房间，无法自动生成屋顶");
		return Spawned;
	}

	FScopedTransaction Transaction(LOCTEXT("GenRoofsFromWallsTx", "从闭合墙体一键生成屋顶"));

	int32 TotalFittedWalls = 0;
	for (int32 i = 0; i < Rooms.Num(); ++i)
	{
		const FWorldCreationRoomLoop& Room = Rooms[i];
		const float RoofBaseZ = Room.BaseZ + Room.AverageWallHeight;

		FVector Centroid = FVector::ZeroVector;
		for (const FVector& V : Room.Vertices) Centroid += V;
		Centroid /= static_cast<float>(Room.Vertices.Num());
		Centroid.Z = RoofBaseZ;

		// 自动按最长边确定默认屋脊方向（当用户未指定朝向时）
		float BestEdgeLenSq = 0.0f;
		float AutoYaw = TemplateParams.OrientationYaw;
		if (FMath::IsNearlyZero(TemplateParams.OrientationYaw, 0.5f))
		{
			const int32 N = Room.Vertices.Num();
			for (int32 e = 0; e < N; ++e)
			{
				const FVector Edge = Room.Vertices[(e + 1) % N] - Room.Vertices[e];
				const float LenSq = Edge.SizeSquared2D();
				if (LenSq > BestEdgeLenSq)
				{
					BestEdgeLenSq = LenSq;
					AutoYaw = FMath::RadiansToDegrees(FMath::Atan2(Edge.Y, Edge.X));
				}
			}
		}

		TArray<FVector> Verts = Room.Vertices;
		for (FVector& V : Verts) V.Z = RoofBaseZ;

		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SpawnParams.ObjectFlags = RF_Transactional;
		AWorldCreationRoofActor* Roof = nullptr;
		{
			const FWorldCreationRebuildSuppressor SuppressRebuild;
			Roof = World->SpawnActor<AWorldCreationRoofActor>(
				AWorldCreationRoofActor::StaticClass(), FTransform(Centroid), SpawnParams);
			if (Roof)
			{
				Roof->Modify();
				FRoofParameters RP = TemplateParams;
				RP.BaseZ = RoofBaseZ;
				RP.OrientationYaw = AutoYaw;
				RP.FloorLevel = FloorLevel;
				Roof->SetRoofGeometry(RP, Verts);
				Roof->SetActorLabel(FString::Printf(TEXT("Roof_Auto_%d"), i + 1));
			}
		}
		if (Roof)
		{
			UWorldCreationEditorMode::RebuildBuildActorMesh(Roof);
			Spawned.Add(Roof);

			if (bAutoFitWalls)
			{
				TotalFittedWalls += FitWallsToRoof(World, Roof, false, nullptr);
			}
		}
	}

	if (OutStatusMsg)
	{
		*OutStatusMsg = bAutoFitWalls
			? FString::Printf(TEXT("已按闭合墙体生成 %d 个屋顶，并自动贴合 %d 面山墙/斜顶墙"), Spawned.Num(), TotalFittedWalls)
			: FString::Printf(TEXT("已按闭合墙体生成 %d 个屋顶"), Spawned.Num());
	}
	return Spawned;
}

int32 FWorldCreationArchitectureSolver::FitWallsToRoof(
	UWorld* World,
	AWorldCreationRoofActor* RoofActor,
	bool bWrapTransaction,
	FString* OutStatusMsg)
{
	if (!World || !RoofActor || !IsValid(RoofActor))
	{
		if (OutStatusMsg) *OutStatusMsg = TEXT("请先选中或生成一个有效的屋顶");
		return 0;
	}

	const FRoofParameters& RP = RoofActor->GetRoofParameters();
	if (RP.RoofType == EWorldCreationRoofType::FlatParapet)
	{
		if (OutStatusMsg) *OutStatusMsg = TEXT("平顶女儿墙无需山墙斜顶贴合");
		return 0;
	}

	TUniquePtr<FScopedTransaction> LocalTx;
	if (bWrapTransaction)
	{
		LocalTx = MakeUnique<FScopedTransaction>(LOCTEXT("FitWallsToRoofTx", "贴合下方墙体至屋顶坡面"));
	}

	FVector RidgeA = FVector::ZeroVector;
	FVector RidgeB = FVector::ZeroVector;
	const bool bHasRidge = RoofActor->GetRidgeSegmentWorld(RidgeA, RidgeB);

	int32 FittedCount = 0;
	for (TActorIterator<AWorldCreationWallActor> It(World); It; ++It)
	{
		AWorldCreationWallActor* Wall = *It;
		if (!Wall || !IsValid(Wall) || Wall->HasAnyFlags(RF_Transient) || Wall->IsTemporarilyHiddenInEditor()) continue;
		if (Wall->IsCurvedWall()) continue;

		FWallParameters WP = Wall->GetWallParameters();
		const float WallBaseZ = (WP.StartPoint.Z + WP.EndPoint.Z) * 0.5f;
		// 仅处理底部位于屋顶下方合理层高范围内的墙体
		if (WallBaseZ >= RP.BaseZ - 10.0f || WallBaseZ < RP.BaseZ - 1000.0f)
		{
			continue;
		}

		const FVector2D S2(WP.StartPoint.X, WP.StartPoint.Y);
		const FVector2D E2(WP.EndPoint.X, WP.EndPoint.Y);
		const FVector2D M2 = (S2 + E2) * 0.5f;

		float ZStart = 0.0f, ZEnd = 0.0f, ZMid = 0.0f;
		if (!RoofActor->SampleUndersideHeightAtWorldXY(S2, ZStart, 35.0f) ||
			!RoofActor->SampleUndersideHeightAtWorldXY(E2, ZEnd, 35.0f) ||
			!RoofActor->SampleUndersideHeightAtWorldXY(M2, ZMid, 35.0f))
		{
			continue;
		}

		const float HStart = FMath::Max(ZStart - WallBaseZ, 10.0f);
		const float HEnd = FMath::Max(ZEnd - WallBaseZ, 10.0f);

		bool bUsePeak = false;
		float PeakRatio = 0.5f;
		float PeakH = FMath::Max(HStart, HEnd);

		// 检测墙段是否与屋脊线相交（形成山墙尖顶）
		if (bHasRidge)
		{
			float OutT = 0.0f, OutU = 0.0f;
			FVector2D InterPt;
			if (ArchSolverUtil::SegmentIntersect2D(
				S2, E2,
				FVector2D(RidgeA.X, RidgeA.Y), FVector2D(RidgeB.X, RidgeB.Y),
				OutT, OutU, InterPt))
			{
				if (OutT >= 0.05f && OutT <= 0.95f)
				{
					float ZPeak = 0.0f;
					if (RoofActor->SampleUndersideHeightAtWorldXY(InterPt, ZPeak, 35.0f))
					{
						const float CandPeakH = FMath::Max(ZPeak - WallBaseZ, 10.0f);
						const float LinearAtT = FMath::Lerp(HStart, HEnd, OutT);
						if (CandPeakH > LinearAtT + 2.0f)
						{
							bUsePeak = true;
							PeakRatio = OutT;
							PeakH = CandPeakH;
						}
					}
				}
			}
		}

		// 若未直接与屋脊线段相交（例如四坡端墙折点），采样中点兜底检查是否为尖顶
		if (!bUsePeak)
		{
			const float HMid = FMath::Max(ZMid - WallBaseZ, 10.0f);
			const float LinearMid = 0.5f * (HStart + HEnd);
			if (HMid > LinearMid + 3.0f)
			{
				bUsePeak = true;
				PeakRatio = 0.5f;
				PeakH = HMid;
			}
		}

		Wall->Modify();
		WP.Height = HStart;
		WP.EndHeight = HEnd;
		if (bUsePeak)
		{
			WP.TopProfile = EWallTopProfile::GablePeak;
			WP.PeakOffsetRatio = FMath::Clamp(PeakRatio, 0.05f, 0.95f);
			WP.PeakHeight = PeakH;
		}
		else if (FMath::Abs(HStart - HEnd) > 2.0f)
		{
			WP.TopProfile = EWallTopProfile::Sloped;
		}
		else
		{
			WP.TopProfile = EWallTopProfile::Flat;
		}

		Wall->SetWallParameters(WP);
		++FittedCount;
	}

	if (OutStatusMsg)
	{
		*OutStatusMsg = FString::Printf(TEXT("已将屋顶 %s 下方的 %d 面墙体贴合至屋顶坡面"), *RoofActor->GetActorLabel(), FittedCount);
	}
	return FittedCount;
}

#undef LOCTEXT_NAMESPACE
