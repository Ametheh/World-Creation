// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationRailingTool.h"
#include "WorldCreationEditorMode.h"
#include "WorldCreationMeshBuilder.h"
#include "WorldCreationWallActor.h"
#include "WorldCreationFloorActor.h"
#include "WorldCreationStairActor.h"
#include "WorldCreationRampActor.h"
#include "InteractiveToolManager.h"
#include "BaseBehaviors/ClickDragBehavior.h"
#include "BaseBehaviors/MouseHoverBehavior.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "Engine/HitResult.h"
#include "ScopedTransaction.h"
#include "CanvasTypes.h"
#include "CanvasItem.h"

#define LOCTEXT_NAMESPACE "WorldCreationRailingTool"

UInteractiveTool* UWorldCreationRailingToolBuilder::BuildTool(const FToolBuilderState& SceneState) const
{
	UWorldCreationRailingTool* NewTool = NewObject<UWorldCreationRailingTool>(SceneState.ToolManager);
	NewTool->SetWorld(SceneState.World);
	if (ParentMode) NewTool->SetParentMode(ParentMode);
	return NewTool;
}

UWorldCreationRailingToolProperties::UWorldCreationRailingToolProperties()
{
	RailingHeight = 105;
	PostSpacing = 120;
	HandrailWidth = 8;
	PostSize = 6;
	bIncludeMiddleRail = true;
	bIncludeBottomRail = false;
	RailingMaterial = nullptr;
	bContinuousChain = true;
	bEnableAngleSnap = false;
	SnapAngle = 15;
	bEnableLengthSnap = false;
	SnapLength = 50;
	bShowAnchors = true;
	CurrentLength = 0.0f;
	RailingCount = 0;
	StatusText = TEXT("点击放置护栏起点（支持连续绘制，Enter 结束段 / Esc 取消）");
}

void UWorldCreationRailingTool::SetWorld(UWorld* World)
{
	check(World);
	TargetWorld = World;
}

void UWorldCreationRailingTool::SetParentMode(UWorldCreationEditorMode* InMode)
{
	ParentMode = InMode;
}

void UWorldCreationRailingTool::RefreshAnchorsFromWorld()
{
	PersistentAnchors.Empty();
	if (!TargetWorld || !TargetWorld->PersistentLevel) return;

	for (AActor* Actor : TargetWorld->PersistentLevel->Actors)
	{
		if (!Actor || !IsValid(Actor) || Actor->HasAnyFlags(RF_Transient) || Actor->IsTemporarilyHiddenInEditor())
		{
			continue;
		}
		if (const AWorldCreationFloorActor* F = Cast<AWorldCreationFloorActor>(Actor))
		{
			const float TopZ = F->GetFloorParameters().Height;
			for (const FVector& V : F->GetVertices())
			{
				PersistentAnchors.AddUnique(FVector(V.X, V.Y, TopZ));
			}
			for (const FFloorHole& Hole : F->GetHoles())
			{
				for (const FVector& V : Hole.Vertices)
				{
					PersistentAnchors.AddUnique(FVector(V.X, V.Y, TopZ));
				}
			}
		}
		else if (const AWorldCreationWallActor* W = Cast<AWorldCreationWallActor>(Actor))
		{
			const FWallParameters& P = W->GetWallParameters();
			if (!ParentMode || P.FloorLevel == ParentMode->ActiveFloorLevel)
			{
				PersistentAnchors.AddUnique(P.StartPoint);
				PersistentAnchors.AddUnique(P.EndPoint);
			}
		}
		else if (const AWorldCreationRailingActor* R = Cast<AWorldCreationRailingActor>(Actor))
		{
			const FRailingParameters& P = R->GetRailingParameters();
			PersistentAnchors.AddUnique(FVector(P.StartPoint.X, P.StartPoint.Y, P.StartPoint.Z + P.StartZOffset));
			PersistentAnchors.AddUnique(FVector(P.EndPoint.X, P.EndPoint.Y, P.EndPoint.Z + P.EndZOffset));
		}
		else if (const AWorldCreationStairActor* S = Cast<AWorldCreationStairActor>(Actor))
		{
			const FStairParameters& P = S->GetStairParameters();
			PersistentAnchors.AddUnique(P.StartPoint);
			PersistentAnchors.AddUnique(FVector(P.EndPoint.X, P.EndPoint.Y, P.StartPoint.Z + P.TotalHeight));
		}
		else if (const AWorldCreationRampActor* Rm = Cast<AWorldCreationRampActor>(Actor))
		{
			const FRampParameters& P = Rm->GetRampParameters();
			PersistentAnchors.AddUnique(FVector(P.StartPoint.X, P.StartPoint.Y, P.StartPoint.Z + P.StartHeight));
			PersistentAnchors.AddUnique(FVector(P.EndPoint.X, P.EndPoint.Y, P.StartPoint.Z + P.EndHeight));
		}
	}
}

void UWorldCreationRailingTool::Setup()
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
		if (FindRayHit(DevicePos.WorldRay, HitPos).bHit)
		{
			bool bSnappedAnchor = false;
			const FVector Pos = SnapPoint(HitPos, bIsDrawing, bSnappedAnchor);
			bHasHighlightedAnchor = bSnappedAnchor;
			if (bSnappedAnchor) HighlightedAnchor = Pos;
			if (bIsDrawing)
			{
				CurrentEndPoint = Pos;
				if (Properties) Properties->CurrentLength = FVector::Dist2D(StartPoint, CurrentEndPoint);
			}
		}
	};
	HoverBehavior->OnUpdateHoverFunc = [this](const FInputDeviceRay& DevicePos) -> bool
	{
		FVector HitPos;
		if (FindRayHit(DevicePos.WorldRay, HitPos).bHit)
		{
			bool bSnappedAnchor = false;
			const FVector Pos = SnapPoint(HitPos, bIsDrawing, bSnappedAnchor);
			bHasHighlightedAnchor = bSnappedAnchor;
			if (bSnappedAnchor) HighlightedAnchor = Pos;
			if (bIsDrawing)
			{
				CurrentEndPoint = Pos;
				if (Properties) Properties->CurrentLength = FVector::Dist2D(StartPoint, CurrentEndPoint);
			}
		}
		return true;
	};
	HoverBehavior->OnEndHoverFunc = [this]()
	{
		bHasHighlightedAnchor = false;
	};
	AddInputBehavior(HoverBehavior);

	Properties = NewObject<UWorldCreationRailingToolProperties>(this, TEXT("Railing Settings"));
	AddToolPropertySource(Properties);

	if (ParentMode)
	{
		Properties->RailingHeight = ParentMode->SavedRailingHeight;
		Properties->PostSpacing = ParentMode->SavedRailingPostSpacing;
		Properties->HandrailWidth = ParentMode->SavedRailingHandrailWidth;
		Properties->PostSize = ParentMode->SavedRailingPostSize;
		Properties->bIncludeMiddleRail = ParentMode->SavedRailingMiddleRail;
		Properties->bIncludeBottomRail = ParentMode->SavedRailingBottomRail;
		Properties->RailingMaterial = ParentMode->SavedRailingMaterial;
		Properties->bContinuousChain = ParentMode->SavedRailingContinuous;
		Properties->bEnableAngleSnap = ParentMode->SavedRailingEnableAngleSnap;
		Properties->SnapAngle = ParentMode->SavedRailingSnapAngle;
		Properties->bEnableLengthSnap = ParentMode->SavedRailingEnableLengthSnap;
		Properties->SnapLength = ParentMode->SavedRailingSnapLength;
		Properties->bShowAnchors = ParentMode->SavedRailingShowAnchors;
	}

	RefreshAnchorsFromWorld();
}

void UWorldCreationRailingTool::Shutdown(EToolShutdownType ShutdownType)
{
	SyncPropertiesToMode();
	bIsDrawing = false;
	UInteractiveTool::Shutdown(ShutdownType);
}

void UWorldCreationRailingTool::SyncPropertiesToMode()
{
	if (!ParentMode || !Properties) return;
	ParentMode->SavedRailingHeight = Properties->RailingHeight;
	ParentMode->SavedRailingPostSpacing = Properties->PostSpacing;
	ParentMode->SavedRailingHandrailWidth = Properties->HandrailWidth;
	ParentMode->SavedRailingPostSize = Properties->PostSize;
	ParentMode->SavedRailingMiddleRail = Properties->bIncludeMiddleRail;
	ParentMode->SavedRailingBottomRail = Properties->bIncludeBottomRail;
	ParentMode->SavedRailingMaterial = Properties->RailingMaterial;
	ParentMode->SavedRailingContinuous = Properties->bContinuousChain;
	ParentMode->SavedRailingEnableAngleSnap = Properties->bEnableAngleSnap;
	ParentMode->SavedRailingSnapAngle = Properties->SnapAngle;
	ParentMode->SavedRailingEnableLengthSnap = Properties->bEnableLengthSnap;
	ParentMode->SavedRailingSnapLength = Properties->SnapLength;
	ParentMode->SavedRailingShowAnchors = Properties->bShowAnchors;
}

void UWorldCreationRailingTool::OnPropertyModified(UObject* PropertySet, FProperty* Property)
{
	if (PropertySet != Properties) return;
	SyncPropertiesToMode();
}

FInputRayHit UWorldCreationRailingTool::FindRayHit(const FRay& WorldRay, FVector& HitPos) const
{
	const float WorkZ = ParentMode ? ParentMode->GetActiveWorkPlaneZ() : 0.0f;

	if (ParentMode && ParentMode->bLockToWorkPlane)
	{
		if (FMath::Abs(WorldRay.Direction.Z) > KINDA_SMALL_NUMBER)
		{
			const float T = (WorkZ - WorldRay.Origin.Z) / WorldRay.Direction.Z;
			if (T > 0.0f)
			{
				HitPos = WorldRay.Origin + WorldRay.Direction * T;
				HitPos.Z = WorkZ;
				return FInputRayHit(T);
			}
		}
		return FInputRayHit();
	}

	if (TargetWorld)
	{
		FHitResult HitResult;
		FCollisionQueryParams QueryParams;
		if (TargetWorld->LineTraceSingleByChannel(HitResult, WorldRay.Origin, WorldRay.Origin + WorldRay.Direction * 100000.0f, ECC_Visibility, QueryParams))
		{
			HitPos = HitResult.ImpactPoint;
			return FInputRayHit(HitResult.Distance);
		}
	}

	if (FMath::Abs(WorldRay.Direction.Z) > KINDA_SMALL_NUMBER)
	{
		const float T = (WorkZ - WorldRay.Origin.Z) / WorldRay.Direction.Z;
		if (T > 0.0f)
		{
			HitPos = WorldRay.Origin + WorldRay.Direction * T;
			HitPos.Z = WorkZ;
			return FInputRayHit(T);
		}
	}
	return FInputRayHit();
}

FVector UWorldCreationRailingTool::SnapPoint(const FVector& RawPos, bool bApplyRelativeSnaps, bool& bOutSnappedAnchor) const
{
	bOutSnappedAnchor = false;
	const bool bLockWorkPlane = ParentMode && ParentMode->bLockToWorkPlane;
	const float WorkZ = ParentMode ? ParentMode->GetActiveWorkPlaneZ() : RawPos.Z;

	if (Properties && Properties->bShowAnchors)
	{
		float BestDist = 45.0f;
		FVector BestAnchor = RawPos;
		for (const FVector& AP : PersistentAnchors)
		{
			const float D = FVector::Dist2D(RawPos, AP);
			if (D < BestDist)
			{
				BestDist = D;
				BestAnchor = AP;
				bOutSnappedAnchor = true;
			}
		}
		if (bOutSnappedAnchor)
		{
			if (bLockWorkPlane) BestAnchor.Z = WorkZ;
			return BestAnchor;
		}
	}

	FVector Result = RawPos;
	if (bLockWorkPlane) Result.Z = WorkZ;

	if (bApplyRelativeSnaps && Properties)
	{
		FVector Delta(Result.X - StartPoint.X, Result.Y - StartPoint.Y, 0.0f);
		float Dist = Delta.Size();
		if (Dist > 1.0f)
		{
			float AngleRad = FMath::Atan2(Delta.Y, Delta.X);
			if (Properties->bEnableAngleSnap && Properties->SnapAngle > 0)
			{
				const float StepRad = FMath::DegreesToRadians(static_cast<float>(Properties->SnapAngle));
				AngleRad = FMath::RoundToFloat(AngleRad / StepRad) * StepRad;
			}
			if (Properties->bEnableLengthSnap && Properties->SnapLength > 0)
			{
				const float StepLen = static_cast<float>(Properties->SnapLength);
				Dist = FMath::Max(StepLen, FMath::RoundToFloat(Dist / StepLen) * StepLen);
			}
			Result.X = StartPoint.X + FMath::Cos(AngleRad) * Dist;
			Result.Y = StartPoint.Y + FMath::Sin(AngleRad) * Dist;
		}
	}

	return Result;
}

void UWorldCreationRailingTool::SpawnRailingSegment(const FVector& P0, const FVector& P1)
{
	if (!TargetWorld || !Properties || FVector::Dist2D(P0, P1) < 5.0f) return;

	FScopedTransaction Transaction(LOCTEXT("CreateRailingTransaction", "绘制护栏"));

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AWorldCreationRailingActor* NewRailing = nullptr;
	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		NewRailing = TargetWorld->SpawnActor<AWorldCreationRailingActor>(
			AWorldCreationRailingActor::StaticClass(),
			FVector::ZeroVector,
			FRotator::ZeroRotator,
			SpawnParams);

		if (NewRailing)
		{
			NewRailing->Modify();

			FRailingParameters Params;
			Params.StartPoint = P0;
			Params.EndPoint = P1;
			Params.StartZOffset = 0.0f;
			Params.EndZOffset = 0.0f;
			Params.RailingHeight = static_cast<float>(Properties->RailingHeight);
			Params.HandrailWidth = static_cast<float>(Properties->HandrailWidth);
			Params.HandrailThickness = FMath::Max(4.0f, static_cast<float>(Properties->HandrailWidth) * 0.75f);
			Params.PostSpacing = static_cast<float>(Properties->PostSpacing);
			Params.PostSize = static_cast<float>(Properties->PostSize);
			Params.bIncludeMiddleRail = Properties->bIncludeMiddleRail;
			Params.bIncludeBottomRail = Properties->bIncludeBottomRail;
			Params.RailingMaterial = Properties->RailingMaterial;
			Params.FloorLevel = ParentMode ? ParentMode->ActiveFloorLevel : 0;

			NewRailing->SetRailingParameters(Params);
			if (ParentMode) ParentMode->AssignWorldCreationFolder(NewRailing);

			Properties->RailingCount++;
			NewRailing->SetActorLabel(FString::Printf(TEXT("Railing_%d"), Properties->RailingCount));
		}
	}

	if (NewRailing)
	{
		UWorldCreationEditorMode::RebuildBuildActorMesh(NewRailing);
		SpawnedRailings.Add(NewRailing);

		Properties->StatusText = FString::Printf(TEXT("已生成 %s（长 %.0f cm）"), *NewRailing->GetActorLabel(), FVector::Dist2D(P0, P1));
		RefreshAnchorsFromWorld();
	}
}

void UWorldCreationRailingTool::FinishCurrentChain()
{
	bIsDrawing = false;
	if (Properties)
	{
		Properties->CurrentLength = 0.0f;
		Properties->StatusText = TEXT("已结束当前护栏链，点击可开启新段");
	}
}

void UWorldCreationRailingTool::CancelDrawing()
{
	bIsDrawing = false;
	if (Properties)
	{
		Properties->CurrentLength = 0.0f;
		Properties->StatusText = TEXT("已取消当前护栏绘制");
	}
}

void UWorldCreationRailingTool::UndoLastSegment()
{
	if (!TargetWorld) return;

	while (SpawnedRailings.Num() > 0)
	{
		AWorldCreationRailingActor* Last = SpawnedRailings.Pop().Get();
		if (Last && IsValid(Last))
		{
			const FVector PrevStart = Last->GetRailingParameters().StartPoint;
			FScopedTransaction Transaction(LOCTEXT("UndoRailingSegmentTransaction", "回退上一护栏段"));
			Last->Modify();
			TargetWorld->EditorDestroyActor(Last, true);

			if (bIsDrawing)
			{
				StartPoint = PrevStart;
			}
			if (Properties)
			{
				Properties->RailingCount = FMath::Max(0, Properties->RailingCount - 1);
				Properties->StatusText = TEXT("已回退上一护栏段");
			}
			RefreshAnchorsFromWorld();
			return;
		}
	}

	if (bIsDrawing)
	{
		CancelDrawing();
	}
}

FInputRayHit UWorldCreationRailingTool::CanBeginClickDragSequence(const FInputDeviceRay& PressPos)
{
	FVector Temp;
	return FindRayHit(PressPos.WorldRay, Temp);
}

void UWorldCreationRailingTool::OnClickPress(const FInputDeviceRay& PressPos)
{
	FVector HitPos;
	if (!FindRayHit(PressPos.WorldRay, HitPos).bHit) return;

	bool bSnappedAnchor = false;
	const FVector Pos = SnapPoint(HitPos, bIsDrawing, bSnappedAnchor);

	if (!bIsDrawing)
	{
		StartPoint = Pos;
		CurrentEndPoint = Pos;
		bIsDrawing = true;
		if (Properties)
		{
			Properties->CurrentLength = 0.0f;
			Properties->StatusText = TEXT("已设起点，点击终点生成护栏（Enter 结束连续绘制 / Esc 取消）");
		}
	}
	else
	{
		if (FVector::Dist2D(StartPoint, Pos) >= 5.0f)
		{
			SpawnRailingSegment(StartPoint, Pos);
			if (Properties && Properties->bContinuousChain)
			{
				StartPoint = Pos;
				CurrentEndPoint = Pos;
				Properties->CurrentLength = 0.0f;
			}
			else
			{
				FinishCurrentChain();
			}
		}
	}
}

void UWorldCreationRailingTool::OnClickDrag(const FInputDeviceRay& DragPos)
{
	if (!bIsDrawing) return;
	FVector HitPos;
	if (!FindRayHit(DragPos.WorldRay, HitPos).bHit) return;

	bool bSnappedAnchor = false;
	CurrentEndPoint = SnapPoint(HitPos, true, bSnappedAnchor);
	if (Properties)
	{
		Properties->CurrentLength = FVector::Dist2D(StartPoint, CurrentEndPoint);
	}
}

void UWorldCreationRailingTool::OnClickRelease(const FInputDeviceRay& ReleasePos)
{
	// 支持按住左键拖拽一点距离直接释放生成单段护栏
	if (bIsDrawing && FVector::Dist2D(StartPoint, CurrentEndPoint) >= 25.0f)
	{
		SpawnRailingSegment(StartPoint, CurrentEndPoint);
		if (Properties && Properties->bContinuousChain)
		{
			StartPoint = CurrentEndPoint;
			Properties->CurrentLength = 0.0f;
		}
		else
		{
			FinishCurrentChain();
		}
	}
}

void UWorldCreationRailingTool::OnTerminateDragSequence()
{
}

void UWorldCreationRailingTool::Render(IToolsContextRenderAPI* RenderAPI)
{
	if (!RenderAPI) return;
	if (ParentMode) ParentMode->RenderWorkPlaneGrid(RenderAPI);

	FPrimitiveDrawInterface* PDI = RenderAPI->GetPrimitiveDrawInterface();
	if (!PDI) return;

	if (Properties && Properties->bShowAnchors)
	{
		for (const FVector& AP : PersistentAnchors)
		{
			const bool bHL = bHasHighlightedAnchor && FVector::Dist2D(AP, HighlightedAnchor) < 5.0f;
			const FColor Col = bHL ? FColor::Green : FColor(255, 220, 0);
			const float S = bHL ? 14.0f : 10.0f;
			PDI->DrawLine(AP + FVector(S, 0, 0), AP - FVector(S, 0, 0), Col, SDPG_Foreground, 2.0f, 0.0f, true);
			PDI->DrawLine(AP + FVector(0, S, 0), AP - FVector(0, S, 0), Col, SDPG_Foreground, 2.0f, 0.0f, true);
		}
	}

	if (bIsDrawing)
	{
		const float H = Properties ? static_cast<float>(Properties->RailingHeight) : 105.0f;
		const float PostStep = Properties ? FMath::Max(20.0f, static_cast<float>(Properties->PostSpacing)) : 120.0f;
		const FVector STop = StartPoint + FVector(0, 0, H);
		const FVector ETop = CurrentEndPoint + FVector(0, 0, H);

		PDI->DrawLine(StartPoint, CurrentEndPoint, FColor(100, 220, 255), SDPG_Foreground, 2.0f, 0.0f, true);
		PDI->DrawLine(STop, ETop, FColor(80, 255, 160), SDPG_Foreground, 3.0f, 0.0f, true);

		if (Properties && Properties->bIncludeMiddleRail)
		{
			PDI->DrawLine(StartPoint + FVector(0, 0, H * 0.5f), CurrentEndPoint + FVector(0, 0, H * 0.5f), FColor(80, 220, 140), SDPG_Foreground, 1.5f, 0.0f, true);
		}

		const float Len = FVector::Dist2D(StartPoint, CurrentEndPoint);
		const int32 Spans = FMath::Max(1, FMath::CeilToInt(Len / PostStep));
		for (int32 k = 0; k <= Spans; ++k)
		{
			const float T = static_cast<float>(k) / static_cast<float>(Spans);
			const FVector Base = FMath::Lerp(StartPoint, CurrentEndPoint, T);
			PDI->DrawLine(Base, Base + FVector(0, 0, H), FColor(80, 255, 160), SDPG_Foreground, 2.0f, 0.0f, true);
		}
	}
}

void UWorldCreationRailingTool::DrawHUD(FCanvas* Canvas, IToolsContextRenderAPI* RenderAPI)
{
	if (!Canvas || !RenderAPI || !bIsDrawing) return;

	const float Len = FVector::Dist2D(StartPoint, CurrentEndPoint);
	if (Len < 5.0f) return;

	const FSceneView* View = RenderAPI->GetSceneView();
	if (!View) return;

	const float H = Properties ? static_cast<float>(Properties->RailingHeight) : 105.0f;
	const FVector Mid = (StartPoint + CurrentEndPoint) * 0.5f + FVector(0, 0, H + 16.0f);
	FVector2D ScreenPos;
	if (View->WorldToPixel(Mid, ScreenPos))
	{
		const FString Text = FString::Printf(TEXT("护栏 %.0f cm (高 %.0f cm)"), Len, H);
		FCanvasTextItem TextItem(ScreenPos, FText::FromString(Text), GEngine->GetSmallFont(), FLinearColor::White);
		TextItem.EnableShadow(FLinearColor::Black);
		Canvas->DrawItem(TextItem);
	}
}

#undef LOCTEXT_NAMESPACE
