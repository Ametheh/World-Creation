// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationWallTool.h"
#include "WorldCreationEditorMode.h"
#include "WorldCreationArchitectureSolver.h"
#include "WorldCreationMeshBuilder.h"
#include "WorldCreationFloorActor.h"
#include "WorldCreationStairActor.h"
#include "WorldCreationRampActor.h"
#include "InteractiveToolManager.h"
#include "ToolBuilderUtil.h"
#include "BaseBehaviors/ClickDragBehavior.h"
#include "BaseBehaviors/MouseHoverBehavior.h"
#include "BaseBehaviors/MouseWheelBehavior.h"
#include "Framework/Application/SlateApplication.h"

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
	DrawMode = EWallDrawMode::Polyline;
	bRectAutoGenerateFloor = true;
	ArcSegments = 16;
	WallHeight = 300;
	WallThickness = 20;
	WallMaterial = nullptr;
	OuterMaterial = nullptr;
	InnerMaterial = nullptr;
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

	// 修饰键 + 滚轮：Ctrl 调整墙体厚度，Shift 调整墙体高度（固定步长 10 cm）
	UMouseWheelInputBehavior* WheelBehavior = NewObject<UMouseWheelInputBehavior>();
	WheelBehavior->Initialize(this);
	WheelBehavior->ModifierCheckFunc = [](const FInputDeviceState& InputState)
	{
		return InputState.bCtrlKeyDown || InputState.bShiftKeyDown;
	};
	AddInputBehavior(WheelBehavior);

	auto HandleHoverPoint = [this](const FInputDeviceRay& DevicePos)
	{
		FVector HitPos;
		FInputRayHit Hit = FindRayHit(DevicePos.WorldRay, HitPos);
		if (!Hit.bHit)
		{
			return;
		}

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
		if (!bHasHighlightedAnchor && Properties->bAutoSplitIntersectingWalls && Properties->DrawMode == EWallDrawMode::Polyline)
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
			if (Properties->DrawMode == EWallDrawMode::Arc && ArcStage == 2)
			{
				CurrentArcOffset = ComputeArcOffsetFromPoint(HitPos);
				UpdatePreview();
				return;
			}

			FVector Pos = HitPos;
			bool bSnapped = false;
			if (Properties->bShowAnchors)
			{
				Pos = SnapToAnchor(HitPos, bSnapped);
			}
			if (!bSnapped)
			{
				if (bHasTJunctionSnap)
				{
					Pos = TJunctionSnapPos;
				}
				else if (Properties->DrawMode == EWallDrawMode::Rectangle)
				{
					if (Properties->bEnableLengthSnap)
					{
						const float Step = static_cast<float>(FMath::Max(Properties->SnapLength, 1));
						Pos.X = StartPoint.X + FMath::RoundToFloat((HitPos.X - StartPoint.X) / Step) * Step;
						Pos.Y = StartPoint.Y + FMath::RoundToFloat((HitPos.Y - StartPoint.Y) / Step) * Step;
						Pos.Z = StartPoint.Z;
					}
					else
					{
						Pos = FVector(HitPos.X, HitPos.Y, StartPoint.Z);
					}
				}
				else
				{
					Pos = SnapEndPointWithLength(HitPos);
				}
			}
			EndPoint = Pos;
			UpdatePreview();
		}
	};

	ULocalMouseHoverBehavior* HoverBehavior = NewObject<ULocalMouseHoverBehavior>();
	HoverBehavior->Initialize();
	HoverBehavior->BeginHitTestFunc = [this](const FInputDeviceRay& PressPos) -> FInputRayHit
	{
		FVector Temp;
		return FindRayHit(PressPos.WorldRay, Temp);
	};
	HoverBehavior->OnBeginHoverFunc = HandleHoverPoint;
	HoverBehavior->OnUpdateHoverFunc = [HandleHoverPoint](const FInputDeviceRay& DevicePos) -> bool
	{
		HandleHoverPoint(DevicePos);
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
		Properties->DrawMode = static_cast<EWallDrawMode>(FMath::Clamp(ParentMode->SavedWallDrawMode, 0, 2));
		Properties->bRectAutoGenerateFloor = ParentMode->SavedWallRectAutoFloor;
		Properties->ArcSegments = ParentMode->SavedWallArcSegments;
		Properties->WallHeight = ParentMode->SavedWallHeight;
		Properties->WallThickness = ParentMode->SavedWallThickness;
		Properties->WallMaterial = ParentMode->SavedWallMaterial;
		Properties->OuterMaterial = ParentMode->SavedWallOuterMaterial;
		Properties->InnerMaterial = ParentMode->SavedWallInnerMaterial;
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
	ArcStage = 0;
	CurrentArcOffset = 0.0f;
	bHasHighlightedAnchor = false;
	SpawnedWalls.Empty();
	PersistentAnchors.Empty();

	RefreshAnchorsFromWorld();
	SetDrawMode(Properties->DrawMode);
}

void UWorldCreationWallTool::Shutdown(EToolShutdownType ShutdownType)
{
	if (ParentMode)
	{
		ParentMode->SaveSettingsToConfig();
	}
	if (PreviewWallActor)
	{
		PreviewWallActor->Destroy();
		PreviewWallActor = nullptr;
	}
	bIsDrawing = false;
	bHasValidStart = false;
	bHasFirstWall = false;
	ArcStage = 0;
	CurrentArcOffset = 0.0f;
	UInteractiveTool::Shutdown(ShutdownType);
}

void UWorldCreationWallTool::SetDrawMode(EWallDrawMode NewMode)
{
	if (!Properties) return;
	if (bIsDrawing)
	{
		StopDrawing();
	}
	Properties->DrawMode = NewMode;
	if (ParentMode)
	{
		ParentMode->SavedWallDrawMode = static_cast<int32>(NewMode);
	}

	switch (NewMode)
	{
	case EWallDrawMode::Polyline:
		Properties->StatusText = TEXT("折线模式：点击放置起点并连续绘墙（Enter 结束 / 靠近起点闭合）");
		break;
	case EWallDrawMode::Rectangle:
		Properties->StatusText = TEXT("矩形房间模式：点击第一角点，再点击对角点一键生成四面闭合墙");
		break;
	case EWallDrawMode::Arc:
		Properties->StatusText = TEXT("弧形墙模式：依次点击起点、终点，再移动确定弧高并点击完成");
		break;
	}
}

float UWorldCreationWallTool::ComputeArcOffsetFromPoint(const FVector& Pt) const
{
	const FVector Chord = EndPoint - StartPoint;
	const float ChordLen = Chord.Size2D();
	if (ChordLen < 1.0f) return 0.0f;

	const FVector Mid = (StartPoint + EndPoint) * 0.5f;
	const FVector Forward = Chord.GetSafeNormal2D();
	const FVector Right(-Forward.Y, Forward.X, 0.0f);
	float Offset = FVector::DotProduct(FVector(Pt.X - Mid.X, Pt.Y - Mid.Y, 0.0f), Right);

	if (Properties && Properties->bEnableLengthSnap)
	{
		const float Step = static_cast<float>(FMath::Max(Properties->SnapLength, 5));
		Offset = FMath::RoundToFloat(Offset / Step) * Step;
	}

	const float MaxSagitta = ChordLen * 0.85f;
	return FMath::Clamp(Offset, -MaxSagitta, MaxSagitta);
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
	if (!HitResult.bHit)
	{
		return;
	}

	// === 1. 矩形房间绘制模式 ===
	if (Properties->DrawMode == EWallDrawMode::Rectangle)
	{
		if (!bIsDrawing)
		{
			if (Properties->bShowAnchors) RefreshAnchorsFromWorld();
			else PersistentAnchors.Empty();

			bool bSnapped = false;
			StartPoint = Properties->bShowAnchors ? SnapToAnchor(HitPos, bSnapped) : HitPos;
			EndPoint = StartPoint;
			bIsDrawing = true;
			bHasValidStart = true;
			Properties->StatusText = TEXT("矩形房间：移动并点击对角点生成闭合房间（Esc 取消）");
		}
		else
		{
			bool bSnapped = false;
			FVector Corner2 = Properties->bShowAnchors ? SnapToAnchor(HitPos, bSnapped) : HitPos;
			if (!bSnapped && Properties->bEnableLengthSnap)
			{
				const float Step = static_cast<float>(FMath::Max(Properties->SnapLength, 1));
				Corner2.X = StartPoint.X + FMath::RoundToFloat((HitPos.X - StartPoint.X) / Step) * Step;
				Corner2.Y = StartPoint.Y + FMath::RoundToFloat((HitPos.Y - StartPoint.Y) / Step) * Step;
			}
			Corner2.Z = StartPoint.Z;
			EndPoint = Corner2;
			SpawnRectangleRoom();
			StopDrawing();
		}
		return;
	}

	// === 2. 三点弧形墙绘制模式 ===
	if (Properties->DrawMode == EWallDrawMode::Arc)
	{
		if (!bIsDrawing || ArcStage == 0)
		{
			if (Properties->bShowAnchors) RefreshAnchorsFromWorld();
			else PersistentAnchors.Empty();

			bool bSnapped = false;
			StartPoint = Properties->bShowAnchors ? SnapToAnchor(HitPos, bSnapped) : HitPos;
			EndPoint = StartPoint;
			CurrentArcOffset = 0.0f;
			ArcStage = 1;
			bIsDrawing = true;
			bHasValidStart = true;
			Properties->StatusText = TEXT("弧形墙（步骤 2/3）：点击确定弦终点");
		}
		else if (ArcStage == 1)
		{
			bool bSnapped = false;
			FVector Pt = Properties->bShowAnchors ? SnapToAnchor(HitPos, bSnapped) : SnapEndPointWithLength(HitPos);
			Pt.Z = StartPoint.Z;
			if (FVector::Dist2D(StartPoint, Pt) < 10.0f)
			{
				Properties->StatusText = TEXT("起终点距离过近，请重新点击终点");
				return;
			}
			EndPoint = Pt;
			CurrentArcOffset = 0.0f;
			ArcStage = 2;
			Properties->StatusText = TEXT("弧形墙（步骤 3/3）：移动鼠标拉出弧度后点击完成（Esc 取消）");
		}
		else if (ArcStage == 2)
		{
			CurrentArcOffset = ComputeArcOffsetFromPoint(HitPos);
			SpawnCurvedWallActor();
			StopDrawing();
		}
		return;
	}

	// === 3. 连续折线绘制模式 ===
	if (!bIsDrawing)
	{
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
		EndPoint = bSnapped ? SnappedHit : SnapEndPointWithLength(HitPos);
		SpawnWallActor();

		StartPoint = EndPoint;
		EndPoint = StartPoint;
		bHasFirstWall = true;
		Properties->StatusText = FString::Printf(TEXT("点击设置下一点（已建 %d 面墙）"), SpawnedWalls.Num());
	}
}

void UWorldCreationWallTool::OnClickDrag(const FInputDeviceRay& DragPos)
{
	if (!bIsDrawing) return;

	FVector HitPos;
	FInputRayHit HitResult = FindRayHit(DragPos.WorldRay, HitPos);
	if (!HitResult.bHit) return;

	if (Properties->DrawMode == EWallDrawMode::Arc && ArcStage == 2)
	{
		CurrentArcOffset = ComputeArcOffsetFromPoint(HitPos);
		UpdatePreview();
		return;
	}

	FVector Pos = HitPos;
	bool bSnapped = false;
	if (Properties->bShowAnchors)
	{
		Pos = SnapToAnchor(HitPos, bSnapped);
	}
	if (!bSnapped)
	{
		if (Properties->DrawMode == EWallDrawMode::Rectangle)
		{
			if (Properties->bEnableLengthSnap)
			{
				const float Step = static_cast<float>(FMath::Max(Properties->SnapLength, 1));
				Pos.X = StartPoint.X + FMath::RoundToFloat((HitPos.X - StartPoint.X) / Step) * Step;
				Pos.Y = StartPoint.Y + FMath::RoundToFloat((HitPos.Y - StartPoint.Y) / Step) * Step;
			}
			Pos.Z = StartPoint.Z;
		}
		else
		{
			Pos = SnapEndPointWithLength(HitPos);
		}
	}
	EndPoint = Pos;
	UpdatePreview();
}

void UWorldCreationWallTool::OnClickRelease(const FInputDeviceRay& ReleasePos)
{
}

FInputRayHit UWorldCreationWallTool::ShouldRespondToMouseWheel(const FInputDeviceRay& CurrentPos)
{
	if (!Properties || !FSlateApplication::IsInitialized())
	{
		return FInputRayHit();
	}
	const FModifierKeysState Modifiers = FSlateApplication::Get().GetModifierKeys();
	if (Modifiers.IsControlDown() || Modifiers.IsShiftDown())
	{
		return FInputRayHit(TNumericLimits<float>::Max());
	}
	return FInputRayHit();
}

void UWorldCreationWallTool::OnMouseWheelScrollUp(const FInputDeviceRay& CurrentPos)
{
	HandleWheelAdjust(1);
}

void UWorldCreationWallTool::OnMouseWheelScrollDown(const FInputDeviceRay& CurrentPos)
{
	HandleWheelAdjust(-1);
}

void UWorldCreationWallTool::HandleWheelAdjust(int32 Direction)
{
	if (!FSlateApplication::IsInitialized())
	{
		return;
	}
	const FModifierKeysState Modifiers = FSlateApplication::Get().GetModifierKeys();
	if (Modifiers.IsControlDown())
	{
		AdjustWidth(Direction);
	}
	else if (Modifiers.IsShiftDown())
	{
		AdjustHeight(Direction);
	}
}

void UWorldCreationWallTool::AdjustWidth(int32 Direction)
{
	if (!Properties) return;
	constexpr int32 Step = 10;
	const int32 NewValue = FMath::Clamp(Properties->WallThickness + Direction * Step, 1, 500);
	if (NewValue == Properties->WallThickness)
	{
		return;
	}
	Properties->WallThickness = NewValue;
	if (ParentMode)
	{
		ParentMode->SavedWallThickness = NewValue;
	}
	Properties->StatusText = FString::Printf(TEXT("墙体厚度: %d cm  |  墙体高度: %d cm"), Properties->WallThickness, Properties->WallHeight);
	UpdatePreview();
	NotifyOfPropertyChangeByTool(Properties);
}

void UWorldCreationWallTool::AdjustHeight(int32 Direction)
{
	if (!Properties) return;
	constexpr int32 Step = 10;
	const int32 NewValue = FMath::Clamp(Properties->WallHeight + Direction * Step, 10, 1000);
	if (NewValue == Properties->WallHeight)
	{
		return;
	}
	Properties->WallHeight = NewValue;
	if (ParentMode)
	{
		ParentMode->SavedWallHeight = NewValue;
	}
	Properties->StatusText = FString::Printf(TEXT("墙体厚度: %d cm  |  墙体高度: %d cm"), Properties->WallThickness, Properties->WallHeight);
	UpdatePreview();
	NotifyOfPropertyChangeByTool(Properties);
}

FInputRayHit UWorldCreationWallTool::FindRayHit(const FRay& WorldRay, FVector& HitPos)
{
	const float WorkPlaneZ = ParentMode ? ParentMode->GetActiveWorkPlaneZ() : 0.0f;
	const bool bLockWorkPlane = ParentMode ? ParentMode->bLockToWorkPlane : true;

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
	if (!bHasValidStart) return;

	Properties->CurrentLength = FVector::Dist2D(StartPoint, EndPoint);

	if (Properties->DrawMode == EWallDrawMode::Rectangle)
	{
		const float W = FMath::Abs(EndPoint.X - StartPoint.X);
		const float D = FMath::Abs(EndPoint.Y - StartPoint.Y);
		Properties->StatusText = FString::Printf(TEXT("矩形房间预览：%.0f × %.0f cm（点击确认）"), W, D);
		return;
	}

	if (Properties->DrawMode == EWallDrawMode::Arc)
	{
		if (ArcStage == 2)
		{
			Properties->StatusText = FString::Printf(TEXT("弧形墙预览：弦长 %.0f cm | 弧高 %.0f cm（点击确认）"),
				FVector::Dist2D(StartPoint, EndPoint), CurrentArcOffset);
		}
		else
		{
			Properties->StatusText = FString::Printf(TEXT("弧形墙弦长：%.0f cm（点击确定终点）"),
				FVector::Dist2D(StartPoint, EndPoint));
		}
		return;
	}

	if (PreviewWallActor)
	{
		FWallParameters Params;
		Params.StartPoint = StartPoint;
		Params.EndPoint = EndPoint;
		Params.Height = Properties->WallHeight;
		Params.Thickness = Properties->WallThickness;
		Params.WallMaterial = Properties->WallMaterial;
		Params.OuterMaterial = Properties->OuterMaterial;
		Params.InnerMaterial = Properties->InnerMaterial;
		PreviewWallActor->SetWallParameters(Params);
	}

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
	Params.OuterMaterial = Properties->OuterMaterial;
	Params.InnerMaterial = Properties->InnerMaterial;
	Params.FloorLevel = ParentMode ? ParentMode->ActiveFloorLevel : 0;

	const FString Label = FString::Printf(TEXT("Wall_%d"), SpawnedWalls.Num());
	TArray<AWorldCreationWallActor*> CreatedWalls = FWorldCreationArchitectureSolver::SpawnWallWithAutoSplit(
		TargetWorld, Params, Properties->bAutoSplitIntersectingWalls, Label);

	for (AWorldCreationWallActor* W : CreatedWalls)
	{
		if (ParentMode) ParentMode->AssignWorldCreationFolder(W);
		SpawnedWalls.Add(W);
	}
	Properties->WallCount = SpawnedWalls.Num();
	if (Properties->bShowAnchors)
	{
		RefreshAnchorsFromWorld();
	}

	PersistentAnchors.AddUnique(StartPoint);
	PersistentAnchors.AddUnique(EndPoint);
}

void UWorldCreationWallTool::SpawnRectangleRoom()
{
	if (!TargetWorld || !bHasValidStart) return;

	const float MinX = FMath::Min(StartPoint.X, EndPoint.X);
	const float MaxX = FMath::Max(StartPoint.X, EndPoint.X);
	const float MinY = FMath::Min(StartPoint.Y, EndPoint.Y);
	const float MaxY = FMath::Max(StartPoint.Y, EndPoint.Y);
	const float BaseZ = StartPoint.Z;

	if (MaxX - MinX < 10.0f || MaxY - MinY < 10.0f)
	{
		Properties->StatusText = TEXT("矩形尺寸过小，已取消生成");
		return;
	}

	// 逆时针顺序确保 +Y（外墙面）朝向房间内部还是外部？
	// 检查：C0(MinX,MinY)->C1(MinX,MaxY) Dir=(0,+1), Right=(-1,0) 朝外 (-X)！
	// C1(MinX,MaxY)->C2(MaxX,MaxY) Dir=(+1,0), Right=(0,+1) 朝外 (+Y)！
	// C2(MaxX,MaxY)->C3(MaxX,MinY) Dir=(0,-1), Right=(+1,0) 朝外 (+X)！
	// C3(MaxX,MinY)->C0(MinX,MinY) Dir=(-1,0), Right=(0,-1) 朝外 (-Y)！
	// 顺时针方向让所有 4 面墙的 +Y（OuterMaterial）全部统一朝向房间外侧！
	const FVector Corners[4] = {
		FVector(MinX, MinY, BaseZ),
		FVector(MinX, MaxY, BaseZ),
		FVector(MaxX, MaxY, BaseZ),
		FVector(MaxX, MinY, BaseZ)
	};

	FScopedTransaction Transaction(LOCTEXT("SpawnRectRoomTransaction", "拉框生成矩形房间"));
	const int32 FloorLvl = ParentMode ? ParentMode->ActiveFloorLevel : 0;

	for (int32 i = 0; i < 4; ++i)
	{
		FWallParameters Params;
		Params.StartPoint = Corners[i];
		Params.EndPoint = Corners[(i + 1) % 4];
		Params.Height = Properties->WallHeight;
		Params.Thickness = Properties->WallThickness;
		Params.WallMaterial = Properties->WallMaterial;
		Params.OuterMaterial = Properties->OuterMaterial;
		Params.InnerMaterial = Properties->InnerMaterial;
		Params.FloorLevel = FloorLvl;

		const FString Label = FString::Printf(TEXT("RectWall_%d"), i + 1);
		TArray<AWorldCreationWallActor*> Created = FWorldCreationArchitectureSolver::SpawnWallWithAutoSplit(
			TargetWorld, Params, Properties->bAutoSplitIntersectingWalls, Label);
		for (AWorldCreationWallActor* W : Created)
		{
			if (ParentMode) ParentMode->AssignWorldCreationFolder(W);
			SpawnedWalls.Add(W);
		}
	}

	// 各段创建时已由 SpawnWallWithAutoSplit 批量刷新目标墙与邻墙斜切，这里不再逐墙重复更新。

	// 可选一键自动配套地板
	if (Properties->bRectAutoGenerateFloor)
	{
		const float SlabThick = ParentMode ? static_cast<float>(ParentMode->SavedFloorThickness) : 20.0f;
		UMaterialInterface* SlabMat = ParentMode ? ParentMode->SavedFloorMaterial.Get() : nullptr;
		const FVector Center((MinX + MaxX) * 0.5f, (MinY + MaxY) * 0.5f, BaseZ);

		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SpawnParams.ObjectFlags = RF_Transactional;

		FFloorParameters FP;
		FP.Thickness = FMath::Max(SlabThick, 1.0f);
		FP.Height = BaseZ;
		FP.FloorMaterial = SlabMat;
		FP.FloorLevel = FloorLvl;
		TArray<FVector> Verts = { Corners[0], Corners[3], Corners[2], Corners[1] }; // CCW

		AWorldCreationFloorActor* NewFloor = nullptr;
		{
			const FWorldCreationRebuildSuppressor SuppressRebuild;
			NewFloor = TargetWorld->SpawnActor<AWorldCreationFloorActor>(
				AWorldCreationFloorActor::StaticClass(), FTransform(Center), SpawnParams);
			if (NewFloor)
			{
				NewFloor->Modify();
				NewFloor->SetFloorGeometry(FP, Verts);
				NewFloor->SetActorLabel(FString::Printf(TEXT("RoomFloor_%dF"), FloorLvl >= 0 ? FloorLvl + 1 : FloorLvl));
			}
		}
		if (NewFloor)
		{
			UWorldCreationEditorMode::RebuildBuildActorMesh(NewFloor);
			if (ParentMode) ParentMode->AssignWorldCreationFolder(NewFloor);
		}
	}

	Properties->WallCount = SpawnedWalls.Num();
	Properties->StatusText = FString::Printf(TEXT("已生成矩形房间 %.0f × %.0f cm%s"),
		MaxX - MinX, MaxY - MinY, Properties->bRectAutoGenerateFloor ? TEXT("（含地板）") : TEXT(""));
}

void UWorldCreationWallTool::SpawnCurvedWallActor()
{
	if (!TargetWorld || !bHasValidStart) return;

	if (FVector::Dist2D(StartPoint, EndPoint) < 10.0f)
	{
		return;
	}

	FScopedTransaction Transaction(LOCTEXT("SpawnCurvedWallTx", "绘制弧形墙"));

	FWallParameters Params;
	Params.StartPoint = StartPoint;
	Params.EndPoint = EndPoint;
	Params.Height = Properties->WallHeight;
	Params.Thickness = Properties->WallThickness;
	Params.WallMaterial = Properties->WallMaterial;
	Params.OuterMaterial = Properties->OuterMaterial;
	Params.InnerMaterial = Properties->InnerMaterial;
	Params.FloorLevel = ParentMode ? ParentMode->ActiveFloorLevel : 0;
	Params.bIsCurved = FMath::Abs(CurrentArcOffset) > 1.0f;
	Params.CurveArcOffset = CurrentArcOffset;
	Params.ArcSegments = FMath::Clamp(Properties->ArcSegments, 4, 64);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParams.ObjectFlags = RF_Transactional;

	const FVector SpawnPos = (StartPoint + EndPoint) * 0.5f;
	AWorldCreationWallActor* CurvedWall = nullptr;
	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		CurvedWall = TargetWorld->SpawnActor<AWorldCreationWallActor>(
			AWorldCreationWallActor::StaticClass(), FTransform(SpawnPos), SpawnParams);
		if (CurvedWall)
		{
			CurvedWall->Modify();
			CurvedWall->SetWallParameters(Params);
			CurvedWall->SetActorLabel(FString::Printf(TEXT("CurvedWall_%d"), SpawnedWalls.Num() + 1));
			if (ParentMode) ParentMode->AssignWorldCreationFolder(CurvedWall);
		}
	}
	if (CurvedWall)
	{
		AWorldCreationWallActor::UpdateWallAndNeighbors(CurvedWall, TargetWorld);
		SpawnedWalls.Add(CurvedWall);
		Properties->WallCount = SpawnedWalls.Num();
		Properties->StatusText = FString::Printf(TEXT("已创建弧形墙（弧长 %.0f cm，分段 %d）"),
			CurvedWall->GetWallArcLength(), Params.ArcSegments);
	}
}

void UWorldCreationWallTool::StopDrawing()
{
	bIsDrawing = false;
	bHasValidStart = false;
	bHasFirstWall = false;
	ArcStage = 0;
	CurrentArcOffset = 0.0f;
	StartPoint = FVector::ZeroVector;
	EndPoint = FVector::ZeroVector;
	FirstStartPoint = FVector::ZeroVector;
	Properties->CurrentLength = 0.0f;

	if (Properties->bShowAnchors)
	{
		RefreshAnchorsFromWorld();
	}
	else
	{
		PersistentAnchors.Empty();
	}
}

void UWorldCreationWallTool::FinishCurrentChain()
{
	if (bIsDrawing)
	{
		StopDrawing();
		Properties->StatusText = FString::Printf(TEXT("已完成（共 %d 面墙），点击开始新一轮绘制"), SpawnedWalls.Num());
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
	if (Properties->DrawMode == EWallDrawMode::Arc && ArcStage == 2)
	{
		ArcStage = 1;
		CurrentArcOffset = 0.0f;
		Properties->StatusText = TEXT("弧形墙：已退回步骤 2，重新点击弦终点");
		return;
	}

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

			if (bIsDrawing && Properties->DrawMode == EWallDrawMode::Polyline)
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
	TArray<AWorldCreationFloorActor*> Created = FWorldCreationArchitectureSolver::GenerateSlabsFromClosedWalls(
		TargetWorld, FloorLvl, WorkZ, Thickness, Mat, bIsCeiling, nullptr, &StatusMsg);

	if (ParentMode)
	{
		for (AWorldCreationFloorActor* F : Created)
		{
			ParentMode->AssignWorldCreationFolder(F);
		}
	}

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

	if (Properties->bShowAnchors && PersistentAnchors.Num() > 0)
	{
		for (const FVector& AP : PersistentAnchors)
		{
			if (bHasHighlightedAnchor && AP.Equals(HighlightedAnchor))
			{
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

	const float Height = Properties->WallHeight;
	const float HalfT = Properties->WallThickness * 0.5f;
	const FColor Orange(255, 165, 0);

	// === 矩形房间线框预览 ===
	if (Properties->DrawMode == EWallDrawMode::Rectangle)
	{
		const float MinX = FMath::Min(StartPoint.X, EndPoint.X);
		const float MaxX = FMath::Max(StartPoint.X, EndPoint.X);
		const float MinY = FMath::Min(StartPoint.Y, EndPoint.Y);
		const float MaxY = FMath::Max(StartPoint.Y, EndPoint.Y);
		const float BaseZ = StartPoint.Z;

		const FVector C[4] = {
			FVector(MinX, MinY, BaseZ),
			FVector(MinX, MaxY, BaseZ),
			FVector(MaxX, MaxY, BaseZ),
			FVector(MaxX, MinY, BaseZ)
		};
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector& A = C[i];
			const FVector& B = C[(i + 1) % 4];
			PDI->DrawLine(A, B, Orange, SDPG_Foreground, 2.5f, 0.0f, true);
			PDI->DrawLine(A + FVector(0, 0, Height), B + FVector(0, 0, Height), Orange, SDPG_Foreground, 2.5f, 0.0f, true);
			PDI->DrawLine(A, A + FVector(0, 0, Height), Orange, SDPG_Foreground, 2.0f, 0.0f, true);
		}
		return;
	}

	// === 弧形墙线框预览（阶段 2） ===
	if (Properties->DrawMode == EWallDrawMode::Arc && ArcStage == 2 && FMath::Abs(CurrentArcOffset) > 1.0f)
	{
		const float ChordLen = FVector::Dist2D(StartPoint, EndPoint);
		if (ChordLen < 1.0f) return;

		const float L = ChordLen * 0.5f;
		const float S = FMath::Clamp(CurrentArcOffset, -L * 1.8f, L * 1.8f);
		const float AbsS = FMath::Abs(S);
		const float Cy = (S * S - L * L) / (2.0f * S);
		const float R = (L * L + AbsS * AbsS) / (2.0f * AbsS);
		const float HalfSweep = 2.0f * FMath::Atan2(AbsS, L);
		const int32 Segs = FMath::Clamp(Properties->ArcSegments, 4, 64);

		const FVector Mid = (StartPoint + EndPoint) * 0.5f;
		const FVector Forward = (EndPoint - StartPoint).GetSafeNormal2D();
		const FTransform BaseXform(FRotationMatrix::MakeFromX(Forward).Rotator(), Mid);

		// 辅助弦线
		PDI->DrawLine(StartPoint, EndPoint, FColor::Cyan, SDPG_Foreground, 1.0f, 0.0f, true);

		TArray<FVector> OuterPts, InnerPts;
		OuterPts.Reserve(Segs + 1);
		InnerPts.Reserve(Segs + 1);
		for (int32 i = 0; i <= Segs; ++i)
		{
			const float U = static_cast<float>(i) / static_cast<float>(Segs);
			FVector LocalPos, LocalTan;
			if (S > 0.0f)
			{
				const float Theta = (PI * 0.5f) + HalfSweep * (1.0f - 2.0f * U);
				LocalPos = FVector(R * FMath::Cos(Theta), Cy + R * FMath::Sin(Theta), 0.0f);
				LocalTan = FVector(FMath::Sin(Theta), -FMath::Cos(Theta), 0.0f).GetSafeNormal();
			}
			else
			{
				const float Theta = (-PI * 0.5f) - HalfSweep * (1.0f - 2.0f * U);
				LocalPos = FVector(R * FMath::Cos(Theta), Cy + R * FMath::Sin(Theta), 0.0f);
				LocalTan = FVector(-FMath::Sin(Theta), FMath::Cos(Theta), 0.0f).GetSafeNormal();
			}
			const FVector LocalNorm(-LocalTan.Y, LocalTan.X, 0.0f);
			OuterPts.Add(BaseXform.TransformPosition(LocalPos + LocalNorm * HalfT));
			InnerPts.Add(BaseXform.TransformPosition(LocalPos - LocalNorm * HalfT));
		}

		for (int32 i = 0; i < Segs; ++i)
		{
			PDI->DrawLine(OuterPts[i], OuterPts[i + 1], Orange, SDPG_Foreground, 2.5f, 0.0f, true);
			PDI->DrawLine(InnerPts[i], InnerPts[i + 1], Orange, SDPG_Foreground, 2.5f, 0.0f, true);
			PDI->DrawLine(OuterPts[i] + FVector(0, 0, Height), OuterPts[i + 1] + FVector(0, 0, Height), Orange, SDPG_Foreground, 2.5f, 0.0f, true);
			PDI->DrawLine(InnerPts[i] + FVector(0, 0, Height), InnerPts[i + 1] + FVector(0, 0, Height), Orange, SDPG_Foreground, 2.5f, 0.0f, true);
		}
		PDI->DrawLine(OuterPts[0], InnerPts[0], Orange, SDPG_Foreground, 2.0f, 0.0f, true);
		PDI->DrawLine(OuterPts.Last(), InnerPts.Last(), Orange, SDPG_Foreground, 2.0f, 0.0f, true);
		PDI->DrawLine(OuterPts[0], OuterPts[0] + FVector(0, 0, Height), Orange, SDPG_Foreground, 2.0f, 0.0f, true);
		PDI->DrawLine(InnerPts[0], InnerPts[0] + FVector(0, 0, Height), Orange, SDPG_Foreground, 2.0f, 0.0f, true);
		PDI->DrawLine(OuterPts.Last(), OuterPts.Last() + FVector(0, 0, Height), Orange, SDPG_Foreground, 2.0f, 0.0f, true);
		PDI->DrawLine(InnerPts.Last(), InnerPts.Last() + FVector(0, 0, Height), Orange, SDPG_Foreground, 2.0f, 0.0f, true);
		return;
	}

	// === 标准直墙线框预览 ===
	const float Len = FVector::Dist2D(StartPoint, EndPoint);
	if (Len < 1.0f) return;

	FVector Direction = (EndPoint - StartPoint).GetSafeNormal2D();
	FVector Right = FVector::CrossProduct(FVector::UpVector, Direction).GetSafeNormal() * HalfT;

	FVector V0 = StartPoint - Right;
	FVector V1 = StartPoint + Right;
	FVector V2 = EndPoint + Right;
	FVector V3 = EndPoint - Right;
	FVector V4 = V0 + FVector(0, 0, Height);
	FVector V5 = V1 + FVector(0, 0, Height);
	FVector V6 = V2 + FVector(0, 0, Height);
	FVector V7 = V3 + FVector(0, 0, Height);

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
		if (bHasFirstWall && IsNearStartPoint(EndPoint))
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

	UFont* Fnt = GEngine->GetSmallFont();
	const FLinearColor C = FLinearColor::White;

	if (Properties->DrawMode == EWallDrawMode::Rectangle)
	{
		const float W = FMath::Abs(EndPoint.X - StartPoint.X);
		const float D = FMath::Abs(EndPoint.Y - StartPoint.Y);
		if (W < 1.0f && D < 1.0f) return;
		const FString DimText = FString::Printf(TEXT("矩形尺寸: %.0f × %.0f cm  |  面积: %.2f m²"), W, D, (W * D) / 10000.0f);
		const FString HText = FString::Printf(TEXT("墙高: %d cm  |  自动地板: %s"), Properties->WallHeight, Properties->bRectAutoGenerateFloor ? TEXT("开") : TEXT("关"));
		Canvas->DrawShadowedString(20.0f, 60.0f, *DimText, Fnt, C);
		Canvas->DrawShadowedString(20.0f, 80.0f, *HText, Fnt, C);
		return;
	}

	const float Len = FVector::Dist2D(StartPoint, EndPoint);
	if (Len < 1.0f) return;

	if (Properties->DrawMode == EWallDrawMode::Arc && ArcStage == 2 && FMath::Abs(CurrentArcOffset) > 1.0f)
	{
		const float L = Len * 0.5f;
		const float AbsS = FMath::Abs(CurrentArcOffset);
		const float R = (L * L + AbsS * AbsS) / (2.0f * AbsS);
		const float ArcLen = 2.0f * R * (2.0f * FMath::Atan2(AbsS, L));
		const FString ArcText = FString::Printf(TEXT("弧长: %.0f cm  |  弦长: %.0f cm  |  弧高: %.0f cm  |  半径: %.0f cm"),
			ArcLen, Len, CurrentArcOffset, R);
		Canvas->DrawShadowedString(20.0f, 60.0f, *ArcText, Fnt, FLinearColor(0.4f, 0.95f, 1.0f));
		Canvas->DrawShadowedString(20.0f, 80.0f, *FString::Printf(TEXT("高度: %d cm  |  分段: %d"), Properties->WallHeight, Properties->ArcSegments), Fnt, C);
		return;
	}

	const FString LenText = FString::Printf(TEXT("长度: %.0f cm"), Len);
	const FString HText = FString::Printf(TEXT("高度: %d cm"), Properties->WallHeight);
	Canvas->DrawShadowedString(20.0f, 60.0f, *LenText, Fnt, C);
	Canvas->DrawShadowedString(20.0f, 80.0f, *HText, Fnt, C);
}

void UWorldCreationWallTool::OnPropertyModified(UObject* PropertySet, FProperty* Property)
{
	if (PropertySet == Properties)
	{
		const FName PropName = Property ? Property->GetFName() : NAME_None;
		if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationWallToolProperties, DrawMode))
		{
			SetDrawMode(Properties->DrawMode);
		}

		if (Properties->bShowAnchors)
		{
			RefreshAnchorsFromWorld();
		}

		if (ParentMode)
		{
			ParentMode->SavedWallDrawMode = static_cast<int32>(Properties->DrawMode);
			ParentMode->SavedWallRectAutoFloor = Properties->bRectAutoGenerateFloor;
			ParentMode->SavedWallArcSegments = Properties->ArcSegments;
			ParentMode->SavedWallHeight = Properties->WallHeight;
			ParentMode->SavedWallThickness = Properties->WallThickness;
			ParentMode->SavedWallMaterial = Properties->WallMaterial;
			ParentMode->SavedWallOuterMaterial = Properties->OuterMaterial;
			ParentMode->SavedWallInnerMaterial = Properties->InnerMaterial;
			ParentMode->SavedCloseThreshold = Properties->CloseThreshold;
			ParentMode->SavedEnableAngleSnap = Properties->bEnableAngleSnap;
			ParentMode->SavedSnapAngle = Properties->SnapAngle;
			ParentMode->SavedEnableLengthSnap = Properties->bEnableLengthSnap;
			ParentMode->SavedSnapLength = Properties->SnapLength;
			ParentMode->SavedShowAnchors = Properties->bShowAnchors;
			ParentMode->SaveSettingsToConfig();
		}

		UpdatePreview();
	}
}

#undef LOCTEXT_NAMESPACE
