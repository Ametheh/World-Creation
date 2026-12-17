// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationStairTool.h"
#include "WorldCreationEditorMode.h"
#include "WorldCreationMeshBuilder.h"
#include "WorldCreationWallActor.h"
#include "WorldCreationStairActor.h"
#include "WorldCreationRampActor.h"
#include "InteractiveToolManager.h"
#include "BaseBehaviors/ClickDragBehavior.h"
#include "BaseBehaviors/MouseHoverBehavior.h"
#include "BaseBehaviors/MouseWheelBehavior.h"
#include "Framework/Application/SlateApplication.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "Engine/HitResult.h"
#include "ScopedTransaction.h"
#include "CanvasTypes.h"
#include "CanvasItem.h"

#define LOCTEXT_NAMESPACE "WorldCreationStairTool"

UInteractiveTool* UWorldCreationStairToolBuilder::BuildTool(const FToolBuilderState& SceneState) const
{
	UWorldCreationStairTool* NewTool = NewObject<UWorldCreationStairTool>(SceneState.ToolManager);
	NewTool->SetWorld(SceneState.World);
	if (ParentMode) NewTool->SetParentMode(ParentMode);
	return NewTool;
}

UWorldCreationStairToolProperties::UWorldCreationStairToolProperties()
{
	StairWidth = 120;
	StairHeight = 150;
	StepCount = 10;
	StairMaterial = nullptr;
	bEnableAngleSnap = false;
	SnapAngle = 15;
	bEnableLengthSnap = false;
	SnapLength = 100;
	bShowAnchors = false;
	CurrentLength = 0.0f;
	StairCount = 0;
	StatusText = TEXT("点击设置起点");
}

void UWorldCreationStairTool::SetWorld(UWorld* World)
{
	check(World);
	TargetWorld = World;
}

void UWorldCreationStairTool::SetParentMode(UWorldCreationEditorMode* InMode)
{
	ParentMode = InMode;
}

void UWorldCreationStairTool::RefreshAnchorsFromWorld()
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

void UWorldCreationStairTool::Setup()
{
	UInteractiveTool::Setup();

	UClickDragInputBehavior* ClickDragBehavior = NewObject<UClickDragInputBehavior>();
	ClickDragBehavior->Initialize(this);
	AddInputBehavior(ClickDragBehavior);

	// 修饰键 + 滚轮：Ctrl 调整楼梯宽度，Shift 调整楼梯高度（固定步长 10 cm）
	UMouseWheelInputBehavior* WheelBehavior = NewObject<UMouseWheelInputBehavior>();
	WheelBehavior->Initialize(this);
	WheelBehavior->ModifierCheckFunc = [](const FInputDeviceState& InputState)
	{
		return InputState.bCtrlKeyDown || InputState.bShiftKeyDown;
	};
	AddInputBehavior(WheelBehavior);

	// 悬停行为 - 用于锚点高亮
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
			if (Properties->bShowAnchors)
			{
				for (const FVector& AP : PersistentAnchors)
				{
					if (FVector::Dist2D(HitPos, AP) < 50.0f)
					{
						HighlightedAnchor = AP;
						bHasHighlightedAnchor = true;
						break;
					}
				}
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
			if (Properties->bShowAnchors)
			{
				for (const FVector& AP : PersistentAnchors)
				{
					if (FVector::Dist2D(HitPos, AP) < 50.0f)
					{
						HighlightedAnchor = AP;
						bHasHighlightedAnchor = true;
						break;
					}
				}
			}
			if (bIsDrawing && bDragActive)
			{
				FVector Pos;
				if (Properties->bShowAnchors)
				{
					bool bSnapped = false;
					Pos = SnapToAnchor(HitPos, bSnapped);
					if (!bSnapped) Pos = SnapEndPoint(HitPos);
				}
				else
				{
					Pos = SnapEndPoint(HitPos);
				}
				EndPoint = Pos;
				Properties->CurrentLength = FVector::Dist2D(StartPoint, EndPoint);
			}
		}
		return true;
	};
	HoverBehavior->OnEndHoverFunc = [this]()
	{
		bHasHighlightedAnchor = false;
	};
	AddInputBehavior(HoverBehavior);

	Properties = NewObject<UWorldCreationStairToolProperties>(this, "Stair Settings");
	AddToolPropertySource(Properties);

	// 从 EditorMode 恢复持久化参数
	if (ParentMode)
	{
		Properties->StairShape = ParentMode->SavedStairShape;
		Properties->StairStyle = ParentMode->SavedStairStyle;
		Properties->SlabThickness = ParentMode->SavedStairSlabThickness;
		Properties->bTurnRight = ParentMode->SavedStairTurnRight;
		Properties->LandingDepth = ParentMode->SavedStairLandingDepth;
		Properties->WellGap = ParentMode->SavedStairWellGap;
		Properties->InnerRadius = ParentMode->SavedStairInnerRadius;
		Properties->TotalSweepAngle = ParentMode->SavedStairSweepAngle;
		Properties->bClockwise = ParentMode->SavedStairClockwise;
		Properties->StairWidth = ParentMode->SavedStairWidth;
		Properties->StairHeight = ParentMode->SavedStairHeight;
		Properties->StepCount = ParentMode->SavedStepCount;
		Properties->StairMaterial = ParentMode->SavedStairMaterial;
		Properties->bEnableAngleSnap = ParentMode->SavedStairEnableAngleSnap;
		Properties->SnapAngle = ParentMode->SavedStairSnapAngle;
		Properties->bEnableLengthSnap = ParentMode->SavedStairEnableLengthSnap;
		Properties->SnapLength = ParentMode->SavedStairSnapLength;
		Properties->bShowAnchors = ParentMode->SavedStairShowAnchors;
	}

	RefreshAnchorsFromWorld();
}

void UWorldCreationStairTool::Shutdown(EToolShutdownType ShutdownType)
{
	if (ParentMode)
	{
		ParentMode->SaveSettingsToConfig();
	}
	bIsDrawing = false;
	bDragActive = false;
	UInteractiveTool::Shutdown(ShutdownType);
}

FInputRayHit UWorldCreationStairTool::ShouldRespondToMouseWheel(const FInputDeviceRay& CurrentPos)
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

void UWorldCreationStairTool::OnMouseWheelScrollUp(const FInputDeviceRay& CurrentPos)
{
	HandleWheelAdjust(1);
}

void UWorldCreationStairTool::OnMouseWheelScrollDown(const FInputDeviceRay& CurrentPos)
{
	HandleWheelAdjust(-1);
}

void UWorldCreationStairTool::HandleWheelAdjust(int32 Direction)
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

void UWorldCreationStairTool::AdjustWidth(int32 Direction)
{
	if (!Properties) return;
	constexpr int32 Step = 10;
	const int32 NewValue = FMath::Clamp(Properties->StairWidth + Direction * Step, 10, 1000);
	if (NewValue == Properties->StairWidth)
	{
		return;
	}
	Properties->StairWidth = NewValue;
	if (ParentMode)
	{
		ParentMode->SavedStairWidth = NewValue;
	}
	Properties->StatusText = FString::Printf(TEXT("楼梯宽度: %d cm  |  楼梯高度: %d cm"), Properties->StairWidth, Properties->StairHeight);
	NotifyOfPropertyChangeByTool(Properties);
}

void UWorldCreationStairTool::AdjustHeight(int32 Direction)
{
	if (!Properties) return;
	constexpr int32 Step = 10;
	const int32 NewValue = FMath::Clamp(Properties->StairHeight + Direction * Step, 10, 500);
	if (NewValue == Properties->StairHeight)
	{
		return;
	}
	Properties->StairHeight = NewValue;
	if (ParentMode)
	{
		ParentMode->SavedStairHeight = NewValue;
	}
	Properties->StatusText = FString::Printf(TEXT("楼梯宽度: %d cm  |  楼梯高度: %d cm"), Properties->StairWidth, Properties->StairHeight);
	NotifyOfPropertyChangeByTool(Properties);
}

FInputRayHit UWorldCreationStairTool::CanBeginClickDragSequence(const FInputDeviceRay& PressPos)
{
	FVector Temp;
	return FindRayHit(PressPos.WorldRay, Temp);
}

void UWorldCreationStairTool::OnClickPress(const FInputDeviceRay& PressPos)
{
	FVector HitPos;
	FInputRayHit HitResult = FindRayHit(PressPos.WorldRay, HitPos);
	if (!HitResult.bHit) return;

	bool bSnapped = false;
	StartPoint = Properties->bShowAnchors ? SnapToAnchor(HitPos, bSnapped) : HitPos;
	EndPoint = StartPoint;
	bIsDrawing = true;
	bDragActive = true;
	Properties->StatusText = TEXT("拖动设置楼梯长度");
}

void UWorldCreationStairTool::OnClickDrag(const FInputDeviceRay& DragPos)
{
	if (!bDragActive) return;

	FVector HitPos;
	if (FindRayHit(DragPos.WorldRay, HitPos).bHit)
	{
		FVector Pos;
		if (Properties->bShowAnchors)
		{
			bool bSnapped = false;
			Pos = SnapToAnchor(HitPos, bSnapped);
			if (!bSnapped) Pos = SnapEndPoint(HitPos);
		}
		else
		{
			Pos = SnapEndPoint(HitPos);
		}
		EndPoint = Pos;
		Properties->CurrentLength = FVector::Dist2D(StartPoint, EndPoint);
	}
}

void UWorldCreationStairTool::OnClickRelease(const FInputDeviceRay& ReleasePos)
{
	if (!bDragActive) return;
	bDragActive = false;

	if (Properties->CurrentLength >= 10.0f)
		SpawnStairActor();

	StopDrawing();
}

void UWorldCreationStairTool::OnTerminateDragSequence()
{
	if (bDragActive)
	{
		bDragActive = false;
		StopDrawing();
	}
}

void UWorldCreationStairTool::OnPropertyModified(UObject* PropertySet, FProperty* Property)
{
	if (PropertySet == Properties)
	{
		if (Properties->bShowAnchors)
			RefreshAnchorsFromWorld();

		// 保存参数到 EditorMode
		if (ParentMode)
		{
			ParentMode->SavedStairShape = Properties->StairShape;
			ParentMode->SavedStairStyle = Properties->StairStyle;
			ParentMode->SavedStairSlabThickness = Properties->SlabThickness;
			ParentMode->SavedStairTurnRight = Properties->bTurnRight;
			ParentMode->SavedStairLandingDepth = Properties->LandingDepth;
			ParentMode->SavedStairWellGap = Properties->WellGap;
			ParentMode->SavedStairInnerRadius = Properties->InnerRadius;
			ParentMode->SavedStairSweepAngle = Properties->TotalSweepAngle;
			ParentMode->SavedStairClockwise = Properties->bClockwise;
			ParentMode->SavedStairWidth = Properties->StairWidth;
			ParentMode->SavedStairHeight = Properties->StairHeight;
			ParentMode->SavedStepCount = Properties->StepCount;
			ParentMode->SavedStairMaterial = Properties->StairMaterial;
			ParentMode->SavedStairEnableAngleSnap = Properties->bEnableAngleSnap;
			ParentMode->SavedStairSnapAngle = Properties->SnapAngle;
			ParentMode->SavedStairEnableLengthSnap = Properties->bEnableLengthSnap;
			ParentMode->SavedStairSnapLength = Properties->SnapLength;
			ParentMode->SavedStairShowAnchors = Properties->bShowAnchors;
			ParentMode->SaveSettingsToConfig();
		}
	}
}

void UWorldCreationStairTool::SetStairShape(EWorldCreationStairShape NewShape)
{
	if (!Properties) return;
	Properties->StairShape = NewShape;
	if (ParentMode)
	{
		ParentMode->SavedStairShape = NewShape;
		ParentMode->SaveSettingsToConfig();
	}
}

EWorldCreationStairShape UWorldCreationStairTool::GetStairShape() const
{
	return Properties ? Properties->StairShape : EWorldCreationStairShape::Straight;
}

void UWorldCreationStairTool::ToggleOpenSlabStyle()
{
	if (!Properties) return;
	Properties->StairStyle = (Properties->StairStyle == EWorldCreationStairStyle::OpenSlab)
		? EWorldCreationStairStyle::Solid
		: EWorldCreationStairStyle::OpenSlab;
	if (ParentMode)
	{
		ParentMode->SavedStairStyle = Properties->StairStyle;
		ParentMode->SaveSettingsToConfig();
	}
}

bool UWorldCreationStairTool::IsOpenSlabStyle() const
{
	return Properties && Properties->StairStyle == EWorldCreationStairStyle::OpenSlab;
}

void UWorldCreationStairTool::FitToActiveStoryHeight()
{
	if (!Properties || !ParentMode) return;
	const int32 StoryH = FMath::Clamp(FMath::RoundToInt(ParentMode->StoryHeight), 20, 2000);
	const int32 AutoSteps = FMath::Clamp(FMath::RoundToInt(static_cast<float>(StoryH) / 17.0f), 4, 40);
	Properties->StairHeight = StoryH;
	Properties->StepCount = AutoSteps;
	ParentMode->SavedStairHeight = StoryH;
	ParentMode->SavedStepCount = AutoSteps;
	ParentMode->SaveSettingsToConfig();
	Properties->StatusText = FString::Printf(TEXT("已匹配当前层高 %d cm（自动推荐 %d 级台阶，约 %.1f cm/级）"),
		StoryH, AutoSteps, static_cast<float>(StoryH) / static_cast<float>(AutoSteps));
}

void UWorldCreationStairTool::SpawnStairActor()
{
	if (!TargetWorld) return;

	FScopedTransaction Transaction(LOCTEXT("SpawnStairTransaction", "绘制楼梯"));

	const float DragDist = FVector::Dist2D(StartPoint, EndPoint);

	FStairParameters Params;
	Params.Shape = Properties->StairShape;
	Params.Style = Properties->StairStyle;
	Params.SlabThickness = static_cast<float>(Properties->SlabThickness);
	Params.bTurnRight = Properties->bTurnRight;
	Params.LandingDepth = static_cast<float>(Properties->LandingDepth);
	Params.WellGap = static_cast<float>(Properties->WellGap);
	Params.InnerRadius = static_cast<float>(Properties->InnerRadius);
	Params.OuterRadius = (Properties->StairShape == EWorldCreationStairShape::Spiral)
		? FMath::Max(DragDist, static_cast<float>(Properties->InnerRadius) + 50.0f)
		: FMath::Max(static_cast<float>(Properties->StairWidth) + static_cast<float>(Properties->InnerRadius), 150.0f);
	Params.TotalSweepAngle = static_cast<float>(Properties->TotalSweepAngle);
	Params.bClockwise = Properties->bClockwise;
	Params.StartPoint = StartPoint;
	Params.EndPoint = EndPoint;
	Params.Width = static_cast<float>(Properties->StairWidth);
	Params.TotalHeight = static_cast<float>(Properties->StairHeight);
	Params.StepCount = Properties->StepCount;
	Params.StairMaterial = Properties->StairMaterial;
	Params.FloorLevel = ParentMode ? ParentMode->ActiveFloorLevel : 0;

	const FVector Center((StartPoint.X + EndPoint.X) * 0.5f, (StartPoint.Y + EndPoint.Y) * 0.5f, StartPoint.Z);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParams.ObjectFlags = RF_Transactional;

	AWorldCreationStairActor* NewStair = nullptr;
	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		NewStair = TargetWorld->SpawnActor<AWorldCreationStairActor>(Center, FRotator::ZeroRotator, SpawnParams);
		if (NewStair)
		{
			NewStair->Modify();
			NewStair->SetStairParameters(Params);
			NewStair->SetActorLabel(FString::Printf(TEXT("Stair_%d"), SpawnedStairs.Num()));
			if (ParentMode) ParentMode->AssignWorldCreationFolder(NewStair);
		}
	}
	if (NewStair)
	{
		UWorldCreationEditorMode::RebuildBuildActorMesh(NewStair);
		SpawnedStairs.Add(NewStair);
		Properties->StairCount = SpawnedStairs.Num();

		PersistentAnchors.AddUnique(StartPoint);
		PersistentAnchors.AddUnique(EndPoint);
	}
}

void UWorldCreationStairTool::StopDrawing()
{
	bIsDrawing = false;
	StartPoint = FVector::ZeroVector;
	EndPoint = FVector::ZeroVector;
	Properties->CurrentLength = 0.0f;

	if (SpawnedStairs.Num() > 0)
		Properties->StatusText = FString::Printf(TEXT("已完成（共 %d 段楼梯），点击继续绘制"), SpawnedStairs.Num());
	else
		Properties->StatusText = TEXT("点击设置起点");
}

void UWorldCreationStairTool::CancelDrawing()
{
	if (bIsDrawing || bDragActive)
	{
		bDragActive = false;
		StopDrawing();
		Properties->StatusText = TEXT("已取消楼梯绘制");
	}
}

FInputRayHit UWorldCreationStairTool::FindRayHit(const FRay& WorldRay, FVector& HitPos)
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

FVector UWorldCreationStairTool::SnapEndPoint(const FVector& RawEnd) const
{
	FVector Dir2D = RawEnd - StartPoint;
	float Dist = Dir2D.Size2D();
	if (Dist < 1.0f) return RawEnd;

	if (Properties->bShowAnchors)
	{
		bool bSnapped = false;
		FVector AnchorSnap = SnapToAnchor(RawEnd, bSnapped);
		if (bSnapped) return AnchorSnap;
	}

	float AngleDeg = FMath::RadiansToDegrees(FMath::Atan2(Dir2D.Y, Dir2D.X));
	if (Properties->bEnableAngleSnap)
	{
		float SnapStep = (float)Properties->SnapAngle;
		float SnappedAng = FMath::RoundToFloat(AngleDeg / SnapStep) * SnapStep;
		if (FMath::Abs(AngleDeg - SnappedAng) <= SnapStep * 0.5f)
			AngleDeg = SnappedAng;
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

FVector UWorldCreationStairTool::SnapToAnchor(const FVector& RawPos, bool& bOutSnapped) const
{
	bOutSnapped = false;
	float BestDist = 50.0f;
	FVector Best = RawPos;
	for (const FVector& AP : PersistentAnchors)
	{
		float D = FVector::Dist2D(RawPos, AP);
		if (D < BestDist) { BestDist = D; Best = AP; bOutSnapped = true; }
	}
	return Best;
}

void UWorldCreationStairTool::DrawAnchorCross(FPrimitiveDrawInterface* PDI, const FVector& Pos, FColor Col) const
{
	const float S = 15.0f;
	PDI->DrawLine(Pos + FVector( S,  S, 0), Pos + FVector(-S, -S, 0), Col, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(Pos + FVector( S, -S, 0), Pos + FVector(-S,  S, 0), Col, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(Pos + FVector( S, 0, 0), Pos + FVector(-S, 0, 0), Col, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(Pos + FVector(0,  S, 0), Pos + FVector(0, -S, 0), Col, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawPoint(Pos, Col, 6.0f, SDPG_Foreground);
}

void UWorldCreationStairTool::Render(IToolsContextRenderAPI* RenderAPI)
{
	if (ParentMode)
	{
		ParentMode->RenderWorkPlaneGrid(RenderAPI);
	}
	FPrimitiveDrawInterface* PDI = RenderAPI->GetPrimitiveDrawInterface();

	if (Properties->bShowAnchors && PersistentAnchors.Num() > 0)
	{
		for (const FVector& AP : PersistentAnchors)
			DrawAnchorCross(PDI, AP, FColor::Yellow);

		// 绘制高亮锚点
		if (bHasHighlightedAnchor)
			DrawAnchorCross(PDI, HighlightedAnchor, FColor::Red);
	}

	if (!bIsDrawing) return;

	float Len = FVector::Dist2D(StartPoint, EndPoint);
	if (Len < 1.0f) return;

	FVector Dir = (EndPoint - StartPoint).GetSafeNormal2D();
	FVector Right = FVector::CrossProduct(FVector::UpVector, Dir) * (Properties->StairWidth * 0.5f);
	const float H = static_cast<float>(Properties->StairHeight);
	const int32 Steps = FMath::Max(Properties->StepCount, 1);
	const float SlopeDeg = FMath::RadiansToDegrees(FMath::Atan2(H, Len));
	const float RiserH = H / static_cast<float>(Steps);
	const float TreadD = Len / static_cast<float>(Steps);
	const bool bTooSteep = (SlopeDeg > 44.7f || RiserH > 22.0f || TreadD < 20.0f);
	const FColor Blue = bTooSteep ? FColor(255, 70, 70) : FColor(100, 200, 255);

	// 绘制预览线框（根据形态显示旋转圆/L型/U型/直跑）
	if (Properties->StairShape == EWorldCreationStairShape::Spiral)
	{
		const float OuterR = FMath::Max(Len, static_cast<float>(Properties->InnerRadius) + 50.0f);
		const int32 Segs = 24;
		for (int32 s = 0; s < Segs; ++s)
		{
			const float A0 = (2.0f * PI * s) / Segs;
			const float A1 = (2.0f * PI * (s + 1)) / Segs;
			const FVector P0 = StartPoint + FVector(OuterR * FMath::Cos(A0), OuterR * FMath::Sin(A0), 0.0f);
			const FVector P1 = StartPoint + FVector(OuterR * FMath::Cos(A1), OuterR * FMath::Sin(A1), 0.0f);
			PDI->DrawLine(P0, P1, Blue, SDPG_Foreground, 2.0f, 0.0f, true);
			PDI->DrawLine(P0 + FVector(0, 0, H), P1 + FVector(0, 0, H), Blue, SDPG_Foreground, 1.5f, 0.0f, true);
		}
		PDI->DrawLine(StartPoint, StartPoint + FVector(0, 0, H), FColor::Yellow, SDPG_Foreground, 3.0f, 0.0f, true);
		PDI->DrawLine(StartPoint, EndPoint, FColor::Green, SDPG_Foreground, 2.0f, 0.0f, true);
		return;
	}

	FVector V0 = StartPoint - Right;
	FVector V1 = StartPoint + Right;
	FVector V2 = EndPoint + Right;
	FVector V3 = EndPoint - Right;
	FVector V4 = V0 + FVector(0, 0, H);
	FVector V5 = V1 + FVector(0, 0, H);
	FVector V6 = V2 + FVector(0, 0, H);
	FVector V7 = V3 + FVector(0, 0, H);

	PDI->DrawLine(V0, V1, Blue, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V1, V2, Blue, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V2, V3, Blue, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V3, V0, Blue, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V4, V5, Blue, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V5, V6, Blue, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V6, V7, Blue, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V7, V4, Blue, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V0, V4, Blue, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V1, V5, Blue, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V2, V6, Blue, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V3, V7, Blue, SDPG_Foreground, 2.0f, 0.0f, true);
}

void UWorldCreationStairTool::DrawHUD(FCanvas* Canvas, IToolsContextRenderAPI* RenderAPI)
{
	if (!bIsDrawing || !Canvas) return;

	const float Len = FVector::Dist2D(StartPoint, EndPoint);
	if (Len < 1.0f) return;

	const float Rise = static_cast<float>(Properties->StairHeight);
	const int32 Steps = FMath::Max(Properties->StepCount, 1);
	const float SlopeDeg = FMath::RadiansToDegrees(FMath::Atan2(Rise, Len));
	const float RiserH = Rise / static_cast<float>(Steps);
	const float TreadD = Len / static_cast<float>(Steps);
	const bool bTooSteep = (SlopeDeg > 44.7f || RiserH > 22.0f || TreadD < 20.0f);

	const FString Line1 = FString::Printf(TEXT("跨距: %.0f cm | 总高: %d cm | 坡度: %.1f°%s"),
		Len, Properties->StairHeight, SlopeDeg, bTooSteep ? TEXT(" [偏陡警告!]") : TEXT(" [通行良好]"));
	const FString Line2 = FString::Printf(TEXT("踏步: 高 %.1f cm × 深 %.1f cm（共 %d 级）"), RiserH, TreadD, Steps);

	UFont* Fnt = GEngine->GetSmallFont();
	Canvas->DrawShadowedString(20.0f, 60.0f, *Line1, Fnt, bTooSteep ? FLinearColor(1.0f, 0.3f, 0.25f) : FLinearColor(0.45f, 1.0f, 0.55f));
	Canvas->DrawShadowedString(20.0f, 80.0f, *Line2, Fnt, FLinearColor::White);
}

#undef LOCTEXT_NAMESPACE
