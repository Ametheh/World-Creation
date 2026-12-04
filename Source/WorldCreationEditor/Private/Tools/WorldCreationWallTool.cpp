// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationWallTool.h"
#include "WorldCreationEditorMode.h"
#include "WorldCreationArchitectureSolver.h"
#include "WorldCreationStairActor.h"
#include "WorldCreationRampActor.h"
#include "InteractiveToolManager.h"
#include "ToolBuilderUtil.h"
#include "BaseBehaviors/ClickDragBehavior.h"
#include "BaseBehaviors/MouseHoverBehavior.h"

#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "Engine/HitResult.h"
#include "Engine/Engine.h"
#include "ScopedTransaction.h"
#include "CanvasTypes.h"
#include "CanvasItem.h"

#define LOCTEXT_NAMESPACE "WorldCreationWallTool"

//////////////////////////////////////////////////////////////////////////
// ToolBuilder
//////////////////////////////////////////////////////////////////////////

UInteractiveTool* UWorldCreationWallToolBuilder::BuildTool(const FToolBuilderState& SceneState) const
{
	UWorldCreationWallTool* NewTool = NewObject<UWorldCreationWallTool>(SceneState.ToolManager);
	NewTool->SetWorld(SceneState.World);
	if (ParentMode)
	{
		NewTool->SetParentMode(ParentMode);
	}
	return NewTool;
}

//////////////////////////////////////////////////////////////////////////
// ToolProperties
//////////////////////////////////////////////////////////////////////////

UWorldCreationWallToolProperties::UWorldCreationWallToolProperties()
{
	WallHeight = 300;
	WallThickness = 20;
	WallMaterial = nullptr;
	CloseThreshold = 50;
	bEnableAngleSnap = false;
	SnapAngle = 15;
	bEnableLengthSnap = false;
	SnapLength = 100;
	bShowAnchors = false;
	bAutoSplitIntersectingWalls = true;
	CurrentLength = 0.0f;
	WallCount = 0;
	StatusText = TEXT("点击设置起点");
}

//////////////////////////////////////////////////////////////////////////
// Tool
//////////////////////////////////////////////////////////////////////////

void UWorldCreationWallTool::SetWorld(UWorld* World)
{
	check(World);
	TargetWorld = World;
}

void UWorldCreationWallTool::SetParentMode(UWorldCreationEditorMode* InMode)
{
	ParentMode = InMode;
}

// 扫描世界中的所有墙体 Actor（比 TActorIterator 更可靠）
void UWorldCreationWallTool::RefreshAnchorsFromWorld()
{
	PersistentAnchors.Empty();
	if (TargetWorld && TargetWorld->PersistentLevel)
	{
		for (AActor* Actor : TargetWorld->PersistentLevel->Actors)
		{
			if (Actor && IsValid(Actor) && !Actor->HasAnyFlags(RF_Transient) && !Actor->IsTemporarilyHiddenInEditor())
			{
				if (AWorldCreationWallActor* W = Cast<AWorldCreationWallActor>(Actor))
				{
					const FWallParameters& P = W->GetWallParameters();
					if (!ParentMode || P.FloorLevel == ParentMode->ActiveFloorLevel)
					{
						PersistentAnchors.AddUnique(P.StartPoint);
						PersistentAnchors.AddUnique(P.EndPoint);
					}
				}
				else if (AWorldCreationStairActor* S = Cast<AWorldCreationStairActor>(Actor))
				{
					const FStairParameters& P = S->GetStairParameters();
					if (!ParentMode || P.FloorLevel == ParentMode->ActiveFloorLevel)
					{
						PersistentAnchors.AddUnique(P.StartPoint);
						PersistentAnchors.AddUnique(P.EndPoint);
					}
				}
				else if (AWorldCreationRampActor* R = Cast<AWorldCreationRampActor>(Actor))
				{
					const FRampParameters& P = R->GetRampParameters();
					if (!ParentMode || P.FloorLevel == ParentMode->ActiveFloorLevel)
					{
						PersistentAnchors.AddUnique(P.StartPoint);
						PersistentAnchors.AddUnique(P.EndPoint);
					}
				}
			}
		}
	}
}

void UWorldCreationWallTool::Setup()
{
	UInteractiveTool::Setup();

	UClickDragInputBehavior* ClickDragBehavior = NewObject<UClickDragInputBehavior>();
	ClickDragBehavior->Initialize(this);
	AddInputBehavior(ClickDragBehavior);

	ULocalMouseHoverBehavior* HoverBehavior = NewObject<ULocalMouseHoverBehavior>();
	HoverBehavior->Initialize();
	HoverBehavior->BeginHitTestFunc = [this](const FInputDeviceRay& PressPos) -> FInputRayHit
	{
		FVector Temp;
		return FindRayHit(PressPos.WorldRay, Temp);
	};
	HoverBehavior->OnBeginHoverFunc = [this](const FInputDeviceRay& DevicePos)
	{
		FVector HitPos;
		FInputRayHit Hit = FindRayHit(DevicePos.WorldRay, HitPos);
		if (Hit.bHit)
		{
			bHasHighlightedAnchor = false;
			bHasTJunctionSnap = false;
			if (Properties->bShowAnchors)
			{
				for (const FVector& AP : PersistentAnchors)
				{
					if (FVector::Dist2D(HitPos, AP) < Properties->CloseThreshold)
					{
						HighlightedAnchor = AP;
						bHasHighlightedAnchor = true;
						break;
					}
				}
			}
			if (!bHasHighlightedAnchor && Properties->bAutoSplitIntersectingWalls)
			{
				AWorldCreationWallActor* HitMidWall = nullptr;
				const int32 FloorLvl = ParentMode ? ParentMode->ActiveFloorLevel : 0;
				if (FWorldCreationArchitectureSolver::FindSnapPointOnWallSegment(
					TargetWorld, FloorLvl, HitPos, static_cast<float>(Properties->CloseThreshold), TJunctionSnapPos, HitMidWall))
				{
					bHasTJunctionSnap = true;
				}
			}
			if (bIsDrawing && bHasValidStart)
			{
				FVector Pos = EndPoint;
				if (Properties->bShowAnchors)
				{
					bool bSnapped = false;
					Pos = SnapToAnchor(HitPos, bSnapped);
					if (!bSnapped)
					{
						Pos = bHasTJunctionSnap ? TJunctionSnapPos : SnapEndPointWithLength(HitPos);
					}
				}
				else
				{
					Pos = bHasTJunctionSnap ? TJunctionSnapPos : SnapEndPointWithLength(HitPos);
				}
				EndPoint = Pos;
				UpdatePreview();
			}
 		}
 	};
 	HoverBehavior->OnUpdateHoverFunc = [this](const FInputDeviceRay& DevicePos) -> bool
	{
		FVector HitPos;
		FInputRayHit Hit = FindRayHit(DevicePos.WorldRay, HitPos);
		if (Hit.bHit)
		{
			bHasHighlightedAnchor = false;
			bHasTJunctionSnap = false;
			if (Properties->bShowAnchors)
			{
				for (const FVector& AP : PersistentAnchors)
				{
					if (FVector::Dist2D(HitPos, AP) < Properties->CloseThreshold)
					{
						HighlightedAnchor = AP;
						bHasHighlightedAnchor = true;
						break;
					}
				}
			}
			if (!bHasHighlightedAnchor && Properties->bAutoSplitIntersectingWalls)
			{
				AWorldCreationWallActor* HitMidWall = nullptr;
				const int32 FloorLvl = ParentMode ? ParentMode->ActiveFloorLevel : 0;
				if (FWorldCreationArchitectureSolver::FindSnapPointOnWallSegment(
					TargetWorld, FloorLvl, HitPos, static_cast<float>(Properties->CloseThreshold), TJunctionSnapPos, HitMidWall))
				{
					bHasTJunctionSnap = true;
				}
			}
			if (bIsDrawing && bHasValidStart)
			{
				FVector Pos = EndPoint;
				if (Properties->bShowAnchors)
				{
					bool bSnapped = false;
					Pos = SnapToAnchor(HitPos, bSnapped);
					if (!bSnapped)
					{
						Pos = bHasTJunctionSnap ? TJunctionSnapPos : SnapEndPointWithLength(HitPos);
					}
				}
				else
				{
					Pos = bHasTJunctionSnap ? TJunctionSnapPos : SnapEndPointWithLength(HitPos);
				}
				EndPoint = Pos;
				UpdatePreview();
			}
		}
		return true;
	};
	HoverBehavior->OnEndHoverFunc = [this]()
	{
		bHasHighlightedAnchor = false;
		bHasTJunctionSnap = false;
	};
	AddInputBehavior(HoverBehavior);

	Properties = NewObject<UWorldCreationWallToolProperties>(this, "Wall Settings");
	AddToolPropertySource(Properties);

	if (ParentMode)
	{
		Properties->WallHeight = ParentMode->SavedWallHeight;
		Properties->WallThickness = ParentMode->SavedWallThickness;
		Properties->WallMaterial = ParentMode->SavedWallMaterial;
		Properties->CloseThreshold = ParentMode->SavedCloseThreshold;
		Properties->bEnableAngleSnap = ParentMode->SavedEnableAngleSnap;
		Properties->SnapAngle = ParentMode->SavedSnapAngle;
		Properties->bEnableLengthSnap = ParentMode->SavedEnableLengthSnap;
		Properties->SnapLength = ParentMode->SavedSnapLength;
		Properties->bShowAnchors = ParentMode->SavedShowAnchors;
	}

	bIsDrawing = false;
	bHasValidStart = false;
	bHasFirstWall = false;
	bHasHighlightedAnchor = false;
	SpawnedWalls.Empty();
	PersistentAnchors.Empty();

	// 扫描世界中的已有墙体的端点作为锚点
	RefreshAnchorsFromWorld();
}

void UWorldCreationWallTool::Shutdown(EToolShutdownType ShutdownType)
{
	if (PreviewWallActor)
	{
		PreviewWallActor->Destroy();
		PreviewWallActor = nullptr;
	}
	bIsDrawing = false;
	bHasValidStart = false;
	bHasFirstWall = false;
	UInteractiveTool::Shutdown(ShutdownType);
}

FInputRayHit UWorldCreationWallTool::CanBeginClickDragSequence(const FInputDeviceRay& PressPos)
{
	FVector Temp;
	return FindRayHit(PressPos.WorldRay, Temp);
}

void UWorldCreationWallTool::OnClickPress(const FInputDeviceRay& PressPos)
{
	FVector HitPos;
	FInputRayHit HitResult = FindRayHit(PressPos.WorldRay, HitPos);

	if (HitResult.bHit)
	{
		if (!bIsDrawing)
		{
			// 新绘制前保留旧墙锚点（所有世界中的墙体）
			if (Properties->bShowAnchors)
			{
				RefreshAnchorsFromWorld();
			}
			else
			{
				PersistentAnchors.Empty();
			}

			bHasHighlightedAnchor = false;
			bool bSnapped = false;
			StartPoint = Properties->bShowAnchors ? SnapToAnchor(HitPos, bSnapped) : HitPos;
			if (!bSnapped && Properties->bAutoSplitIntersectingWalls)
			{
				AWorldCreationWallActor* HitMidWall = nullptr;
				FVector MidSnapPos;
				const int32 FloorLvl = ParentMode ? ParentMode->ActiveFloorLevel : 0;
				if (FWorldCreationArchitectureSolver::FindSnapPointOnWallSegment(
					TargetWorld, FloorLvl, HitPos, static_cast<float>(Properties->CloseThreshold), MidSnapPos, HitMidWall))
				{
					StartPoint = MidSnapPos;
				}
			}
			EndPoint = StartPoint;
			FirstStartPoint = StartPoint;
			bIsDrawing = true;
			bHasValidStart = true;
			bHasFirstWall = false;
			SpawnedWalls.Empty();
			Properties->StatusText = TEXT("点击设置终点");
		}
		else
		{
			if (bHasFirstWall && IsNearStartPoint(HitPos))
			{
				EndPoint = FirstStartPoint;
				SpawnWallActor();
				Properties->StatusText = FString::Printf(TEXT("已闭合！共 %d 面墙"), SpawnedWalls.Num());
				StopDrawing();
				return;
			}

			bool bSnapped = false;
			FVector SnappedHit = Properties->bShowAnchors ? SnapToAnchor(HitPos, bSnapped) : HitPos;
			if (!bSnapped && Properties->bAutoSplitIntersectingWalls)
			{
				AWorldCreationWallActor* HitMidWall = nullptr;
				FVector MidSnapPos;
				const int32 FloorLvl = ParentMode ? ParentMode->ActiveFloorLevel : 0;
				if (FWorldCreationArchitectureSolver::FindSnapPointOnWallSegment(
					TargetWorld, FloorLvl, HitPos, static_cast<float>(Properties->CloseThreshold), MidSnapPos, HitMidWall))
				{
					SnappedHit = MidSnapPos;
					bSnapped = true;
				}
			}
			if (!bSnapped)
			{
				EndPoint = SnapEndPointWithLength(HitPos);
			}
			else
			{
				EndPoint = SnappedHit;
			}
			SpawnWallActor();

			StartPoint = EndPoint;
			EndPoint = StartPoint;
			bHasFirstWall = true;
			Properties->StatusText = FString::Printf(TEXT("点击设置下一点（已建 %d 面墙）"), SpawnedWalls.Num());
		}
	}
}

void UWorldCreationWallTool::OnClickDrag(const FInputDeviceRay& DragPos)
{
	if (bIsDrawing)
	{
		FVector HitPos;
		FInputRayHit HitResult = FindRayHit(DragPos.WorldRay, HitPos);

		if (HitResult.bHit)
		{
			FVector Pos;
			if (Properties->bShowAnchors)
			{
				bool bSnapped = false;
				Pos = SnapToAnchor(HitPos, bSnapped);
				if (!bSnapped) Pos = SnapEndPointWithLength(HitPos);
			}
			else
			{
				Pos = SnapEndPointWithLength(HitPos);
			}
			EndPoint = Pos;
			UpdatePreview();
		}
	}
}

void UWorldCreationWallTool::OnClickRelease(const FInputDeviceRay& ReleasePos)
{
}

FInputRayHit UWorldCreationWallTool::FindRayHit(const FRay& WorldRay, FVector& HitPos)
{
	const float WorkPlaneZ = ParentMode ? ParentMode->GetActiveWorkPlaneZ() : 0.0f;
	const bool bLockWorkPlane = ParentMode ? ParentMode->bLockToWorkPlane : true;

	// 锁定楼层工作平面模式：严格投影至 Z = WorkPlaneZ，确保多层绘制与空关卡零漂移
	if (bLockWorkPlane)
	{
		if (FMath::Abs(WorldRay.Direction.Z) > 0.001f)
		{
			const float T = (WorkPlaneZ - WorldRay.Origin.Z) / WorldRay.Direction.Z;
			if (T > 0.0f)
			{
				HitPos = WorldRay.Origin + WorldRay.Direction * T;
				return FInputRayHit(T);
			}
		}
		return FInputRayHit();
	}

	// 自由表面模式：先射线检测场景物体，未击中时回退到当前工作平面
	FCollisionObjectQueryParams QueryParams(FCollisionObjectQueryParams::AllObjects);
	FHitResult Result;
	if (TargetWorld->LineTraceSingleByObjectType(Result, WorldRay.Origin, WorldRay.PointAt(999999), QueryParams))
	{
		HitPos = Result.ImpactPoint;
		return FInputRayHit(Result.Distance);
	}

	if (FMath::Abs(WorldRay.Direction.Z) > 0.001f)
	{
		const float T = (WorkPlaneZ - WorldRay.Origin.Z) / WorldRay.Direction.Z;
		if (T > 0.0f)
		{
			HitPos = WorldRay.Origin + WorldRay.Direction * T;
			return FInputRayHit(T);
		}
	}

	return FInputRayHit();
}

void UWorldCreationWallTool::UpdatePreview()
{
	if (PreviewWallActor && bHasValidStart)
	{
		FWallParameters Params;
		Params.StartPoint = StartPoint;
		Params.EndPoint = EndPoint;
		Params.Height = Properties->WallHeight;
		Params.Thickness = Properties->WallThickness;
		Params.WallMaterial = Properties->WallMaterial;

		PreviewWallActor->SetWallParameters(Params);
		Properties->CurrentLength = FVector::Distance(StartPoint, EndPoint);

		if (bHasFirstWall && IsNearStartPoint(EndPoint))
		{
			Properties->StatusText = TEXT("点击以闭合墙体回路！");
		}
		else if (Properties->bEnableAngleSnap)
		{
			FVector Dir = (EndPoint - StartPoint).GetSafeNormal2D();
			float AngleDeg = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
			float Len = FVector::Dist2D(StartPoint, EndPoint);
			FString AngleInfo = FString::Printf(TEXT("角度：%.1f°"), AngleDeg);
			if (Properties->bEnableLengthSnap)
			{
				Properties->StatusText = FString::Printf(TEXT("吸附开启 | %s | 长度吸附：%.0f cm（%d 面墙）"), *AngleInfo, Len, SpawnedWalls.Num());
			}
			else
			{
				Properties->StatusText = FString::Printf(TEXT("吸附开启 | %s（%d 面墙）"), *AngleInfo, SpawnedWalls.Num());
			}
		}
		else if (Properties->bEnableLengthSnap)
		{
			float Len = FVector::Dist2D(StartPoint, EndPoint);
			Properties->StatusText = FString::Printf(TEXT("长度吸附：%.0f / %d cm（%d 面墙）"), Len, Properties->SnapLength, SpawnedWalls.Num());
		}
	}
}

void UWorldCreationWallTool::SpawnWallActor()
{
	if (!TargetWorld || !bHasValidStart)
	{
		return;
	}

	float Length = FVector::Distance(StartPoint, EndPoint);
	if (Length < 1.0f)
	{
		return;
	}

	FScopedTransaction Transaction(LOCTEXT("SpawnWallTransaction", "绘制墙体"));

	FWallParameters Params;
	Params.StartPoint = StartPoint;
	Params.EndPoint = EndPoint;
	Params.Height = Properties->WallHeight;
	Params.Thickness = Properties->WallThickness;
	Params.WallMaterial = Properties->WallMaterial;
	Params.FloorLevel = ParentMode ? ParentMode->ActiveFloorLevel : 0;

	const FString Label = FString::Printf(TEXT("Wall_%d"), SpawnedWalls.Num());
	TArray<AWorldCreationWallActor*> CreatedWalls = FWorldCreationArchitectureSolver::SpawnWallWithAutoSplit(
		TargetWorld, Params, Properties->bAutoSplitIntersectingWalls, Label);

	for (AWorldCreationWallActor* W : CreatedWalls)
	{
		SpawnedWalls.Add(W);
	}
	Properties->WallCount = SpawnedWalls.Num();
	if (Properties->bShowAnchors)
	{
		RefreshAnchorsFromWorld();
	}

	// 直接记录锚点，不依赖从世界读回
	PersistentAnchors.AddUnique(StartPoint);
	PersistentAnchors.AddUnique(EndPoint);
}

void UWorldCreationWallTool::StopDrawing()
{
	bIsDrawing = false;
	bHasValidStart = false;
	bHasFirstWall = false;
	StartPoint = FVector::ZeroVector;
	EndPoint = FVector::ZeroVector;
	FirstStartPoint = FVector::ZeroVector;
	Properties->CurrentLength = 0.0f;

	// 刷新锚点（包含所有世界中的墙体，不限当前会话）
	if (Properties->bShowAnchors)
	{
		RefreshAnchorsFromWorld();
	}
	else
	{
		PersistentAnchors.Empty();
	}

	if (SpawnedWalls.Num() > 0)
	{
		Properties->StatusText = FString::Printf(TEXT("已完成（共 %d 面墙），点击开始新一轮绘制"), SpawnedWalls.Num());
	}
	else
	{
		Properties->StatusText = TEXT("点击设置起点");
	}
}

void UWorldCreationWallTool::FinishCurrentChain()
{
	if (bIsDrawing)
	{
		StopDrawing();
	}
}

void UWorldCreationWallTool::CancelDrawing()
{
	if (bIsDrawing)
	{
		StopDrawing();
		Properties->StatusText = TEXT("已取消当前墙体绘制");
	}
}

void UWorldCreationWallTool::UndoLastWallSegment()
{
	if (SpawnedWalls.Num() > 0 && TargetWorld)
	{
		AWorldCreationWallActor* LastWall = SpawnedWalls.Last();
		SpawnedWalls.Pop();
		if (LastWall && IsValid(LastWall))
		{
			FScopedTransaction Transaction(LOCTEXT("UndoLastWallSegment", "回退上一墙段"));
			const FWallParameters RemovedParams = LastWall->GetWallParameters();
			const FVector PrevStart = RemovedParams.StartPoint;
			LastWall->Modify();
			TargetWorld->EditorDestroyActor(LastWall, true);
			AWorldCreationWallActor::UpdateNeighborsForRemovedWall(RemovedParams, TargetWorld, LastWall);

			if (bIsDrawing)
			{
				StartPoint = PrevStart;
				EndPoint = PrevStart;
				bHasFirstWall = SpawnedWalls.Num() > 0;
			}
		}
		Properties->WallCount = SpawnedWalls.Num();
		RefreshAnchorsFromWorld();
		Properties->StatusText = TEXT("已回退上一墙段");
	}
	else if (bIsDrawing)
	{
		CancelDrawing();
	}
}

void UWorldCreationWallTool::GenerateSlabsFromClosedWalls(bool bIsCeiling)
{
	if (!TargetWorld) return;

	const int32 FloorLvl = ParentMode ? ParentMode->ActiveFloorLevel : 0;
	const float WorkZ = ParentMode ? ParentMode->GetActiveWorkPlaneZ() : 0.0f;
	const float Thickness = ParentMode ? static_cast<float>(ParentMode->SavedFloorThickness) : 20.0f;
	UMaterialInterface* Mat = ParentMode ? ParentMode->SavedFloorMaterial.Get() : nullptr;

	FString StatusMsg;
	FWorldCreationArchitectureSolver::GenerateSlabsFromClosedWalls(
		TargetWorld, FloorLvl, WorkZ, Thickness, Mat, bIsCeiling, nullptr, &StatusMsg);

	if (Properties && !StatusMsg.IsEmpty())
	{
		Properties->StatusText = StatusMsg;
	}
}

bool UWorldCreationWallTool::IsNearStartPoint(const FVector& TestPoint) const
{
	if (!bHasFirstWall) return false;
	return FVector::Dist2D(TestPoint, FirstStartPoint) < Properties->CloseThreshold;
}

FVector UWorldCreationWallTool::SnapToAnchor(const FVector& RawPos, bool& bOutSnapped) const
{
	bOutSnapped = false;
	float BestDist = Properties->CloseThreshold;
	FVector Best = RawPos;
	for (const FVector& AP : PersistentAnchors)
	{
		float D = FVector::Dist2D(RawPos, AP);
		if (D < BestDist)
		{
			BestDist = D;
			Best = AP;
			bOutSnapped = true;
		}
	}
	return Best;
}

FVector UWorldCreationWallTool::SnapEndPointWithLength(const FVector& RawEnd) const
{
	if (!bHasValidStart) return RawEnd;

	FVector Dir2D = RawEnd - StartPoint;
	float Dist = Dir2D.Size2D();
	if (Dist < 1.0f) return RawEnd;

	// 先角度吸附（如果启用）
	float AngleDeg = FMath::RadiansToDegrees(FMath::Atan2(Dir2D.Y, Dir2D.X));
	if (Properties->bEnableAngleSnap)
	{
		float SnapStep = (float)Properties->SnapAngle;
		float SnappedAng = FMath::RoundToFloat(AngleDeg / SnapStep) * SnapStep;
		if (FMath::Abs(AngleDeg - SnappedAng) <= SnapStep * 0.5f)
		{
			AngleDeg = SnappedAng;
		}
	}

	float AngleRad = FMath::DegreesToRadians(AngleDeg);

	// 再长度吸附（如果启用）
	float FinalDist = Dist;
	if (Properties->bEnableLengthSnap)
	{
		float SnapUnit = (float)Properties->SnapLength;
		FinalDist = FMath::RoundToFloat(Dist / SnapUnit) * SnapUnit;
		if (FinalDist < 1.0f) FinalDist = SnapUnit;
	}

	return StartPoint + FVector(FMath::Cos(AngleRad), FMath::Sin(AngleRad), 0.0f) * FinalDist;
}

void UWorldCreationWallTool::DrawAnchorCross(FPrimitiveDrawInterface* PDI, const FVector& Pos, FColor Col) const
{
	const float S = 15.0f;
	PDI->DrawLine(Pos + FVector( S,  S, 0), Pos + FVector(-S, -S, 0), Col, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(Pos + FVector( S, -S, 0), Pos + FVector(-S,  S, 0), Col, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(Pos + FVector( S, 0, 0), Pos + FVector(-S, 0, 0), Col, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(Pos + FVector(0,  S, 0), Pos + FVector(0, -S, 0), Col, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawPoint(Pos, Col, 6.0f, SDPG_Foreground);
}

FVector UWorldCreationWallTool::SnapEndPoint(const FVector& RawEnd) const
{
	if (!Properties->bEnableAngleSnap || !bHasValidStart) return RawEnd;

	FVector Dir2D = RawEnd - StartPoint;
	float Dist = Dir2D.Size2D();
	if (Dist < 1.0f) return RawEnd;

	float AngleDeg = FMath::RadiansToDegrees(FMath::Atan2(Dir2D.Y, Dir2D.X));
	float SnapStep = Properties->SnapAngle;
	float SnappedAngle = FMath::RoundToFloat(AngleDeg / SnapStep) * SnapStep;
	float Diff = FMath::Abs(AngleDeg - SnappedAngle);

	if (Diff <= SnapStep * 0.5f)
	{
		float SnapRad = FMath::DegreesToRadians(SnappedAngle);
		return StartPoint + FVector(FMath::Cos(SnapRad), FMath::Sin(SnapRad), 0.0f) * Dist;
	}
	return RawEnd;
}

void UWorldCreationWallTool::Render(IToolsContextRenderAPI* RenderAPI)
{
	if (ParentMode)
	{
		ParentMode->RenderWorkPlaneGrid(RenderAPI);
	}
	FPrimitiveDrawInterface* PDI = RenderAPI->GetPrimitiveDrawInterface();

	// 仅开启显示锚点时画锚点
	if (Properties->bShowAnchors && PersistentAnchors.Num() > 0)
	{
		for (const FVector& AP : PersistentAnchors)
		{
			if (bHasHighlightedAnchor && AP.Equals(HighlightedAnchor))
			{
				// 高亮锚点：更大更亮
				const float BS = 25.0f;
				FColor HC(0, 255, 100);
				PDI->DrawLine(AP + FVector( BS,  BS, 0), AP + FVector(-BS, -BS, 0), HC, SDPG_Foreground, 3.0f, 0.0f, true);
				PDI->DrawLine(AP + FVector( BS, -BS, 0), AP + FVector(-BS,  BS, 0), HC, SDPG_Foreground, 3.0f, 0.0f, true);
				PDI->DrawLine(AP + FVector( BS, 0, 0), AP + FVector(-BS, 0, 0), HC, SDPG_Foreground, 3.0f, 0.0f, true);
				PDI->DrawLine(AP + FVector(0,  BS, 0), AP + FVector(0, -BS, 0), HC, SDPG_Foreground, 3.0f, 0.0f, true);
				PDI->DrawPoint(AP, HC, 10.0f, SDPG_Foreground);
			}
			else
			{
				DrawAnchorCross(PDI, AP, FColor::Yellow);
			}
		}
	}

	// T 字路口吸附指示（青色菱形十字）
	if (bHasTJunctionSnap)
	{
		const float TS = 20.0f;
		const FColor TCol(0, 220, 255);
		PDI->DrawLine(TJunctionSnapPos + FVector(TS, 0, 0), TJunctionSnapPos + FVector(0, TS, 0), TCol, SDPG_Foreground, 3.0f, 0.0f, true);
		PDI->DrawLine(TJunctionSnapPos + FVector(0, TS, 0), TJunctionSnapPos + FVector(-TS, 0, 0), TCol, SDPG_Foreground, 3.0f, 0.0f, true);
		PDI->DrawLine(TJunctionSnapPos + FVector(-TS, 0, 0), TJunctionSnapPos + FVector(0, -TS, 0), TCol, SDPG_Foreground, 3.0f, 0.0f, true);
		PDI->DrawLine(TJunctionSnapPos + FVector(0, -TS, 0), TJunctionSnapPos + FVector(TS, 0, 0), TCol, SDPG_Foreground, 3.0f, 0.0f, true);
		PDI->DrawPoint(TJunctionSnapPos, TCol, 10.0f, SDPG_Foreground);
	}

	if (!bIsDrawing || !bHasValidStart)
	{
		if (bHasFirstWall && SpawnedWalls.Num() > 0)
		{
			PDI->DrawPoint(FirstStartPoint, FColor::Yellow, 10.0f, SDPG_Foreground);
		}
		return;
	}

	float Len = FVector::Dist2D(StartPoint, EndPoint);
	if (Len < 1.0f) return;

	FVector Direction = (EndPoint - StartPoint).GetSafeNormal2D();
	FVector Right = FVector::CrossProduct(FVector::UpVector, Direction).GetSafeNormal() * (Properties->WallThickness * 0.5f);
	float Height = Properties->WallHeight;

	FVector V0 = StartPoint - Right;
	FVector V1 = StartPoint + Right;
	FVector V2 = EndPoint + Right;
	FVector V3 = EndPoint - Right;
	FVector V4 = V0 + FVector(0, 0, Height);
	FVector V5 = V1 + FVector(0, 0, Height);
	FVector V6 = V2 + FVector(0, 0, Height);
	FVector V7 = V3 + FVector(0, 0, Height);

	FColor Orange(255, 165, 0);

	PDI->DrawLine(V0, V1, Orange, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V1, V2, Orange, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V2, V3, Orange, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V3, V0, Orange, SDPG_Foreground, 2.0f, 0.0f, true);

	PDI->DrawLine(V4, V5, Orange, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V5, V6, Orange, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V6, V7, Orange, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V7, V4, Orange, SDPG_Foreground, 2.0f, 0.0f, true);

	PDI->DrawLine(V0, V4, Orange, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V1, V5, Orange, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V2, V6, Orange, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V3, V7, Orange, SDPG_Foreground, 2.0f, 0.0f, true);

	if (Properties->bShowAnchors)
	{
		DrawAnchorCross(PDI, StartPoint, FColor::Green);
		DrawAnchorCross(PDI, EndPoint, FColor(100, 200, 255));
	}

	if (bHasFirstWall && IsNearStartPoint(EndPoint))
	{
		if (Properties->bShowAnchors)
		{
			DrawAnchorCross(PDI, FirstStartPoint, FColor::Yellow);
		}
	}

	if (Properties->bEnableAngleSnap)
	{
		FVector RefEnd = StartPoint + Direction * (Len + 50.0f);
		PDI->DrawLine(StartPoint, RefEnd, FColor::Cyan, SDPG_Foreground, 1.0f, 0.0f, true);
	}
}

void UWorldCreationWallTool::DrawHUD(FCanvas* Canvas, IToolsContextRenderAPI* RenderAPI)
{
	if (!bIsDrawing || !bHasValidStart || !Canvas) return;

	float Len = FVector::Dist2D(StartPoint, EndPoint);
	if (Len < 1.0f) return;

	float Height = Properties->WallHeight;

	FString LenText = FString::Printf(TEXT("长度: %.0f cm"), Len);
	FString HText = FString::Printf(TEXT("高度: %.0f cm"), Height);

	UFont* Fnt = GEngine->GetSmallFont();
	FLinearColor C = FLinearColor::White;

	Canvas->DrawShadowedString(20.0f, 60.0f, *LenText, Fnt, C);
	Canvas->DrawShadowedString(20.0f, 80.0f, *HText, Fnt, C);
}

void UWorldCreationWallTool::OnPropertyModified(UObject* PropertySet, FProperty* Property)
{
	if (PropertySet == Properties)
	{
		// 当开启显示锚点时，刷新所有锚点
		if (Properties->bShowAnchors)
		{
			RefreshAnchorsFromWorld();
		}

		if (ParentMode)
		{
			ParentMode->SavedWallHeight = Properties->WallHeight;
			ParentMode->SavedWallThickness = Properties->WallThickness;
			ParentMode->SavedWallMaterial = Properties->WallMaterial;
			ParentMode->SavedCloseThreshold = Properties->CloseThreshold;
			ParentMode->SavedEnableAngleSnap = Properties->bEnableAngleSnap;
			ParentMode->SavedSnapAngle = Properties->SnapAngle;
			ParentMode->SavedEnableLengthSnap = Properties->bEnableLengthSnap;
			ParentMode->SavedSnapLength = Properties->SnapLength;
			ParentMode->SavedShowAnchors = Properties->bShowAnchors;
		}

		UpdatePreview();
	}
}

#undef LOCTEXT_NAMESPACE
