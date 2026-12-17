// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationBlockTool.h"
#include "WorldCreationEditorMode.h"
#include "WorldCreationMeshBuilder.h"
#include "WorldCreationWallActor.h"
#include "WorldCreationFloorActor.h"
#include "InteractiveToolManager.h"
#include "BaseBehaviors/ClickDragBehavior.h"
#include "BaseBehaviors/MouseHoverBehavior.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "Engine/HitResult.h"
#include "ScopedTransaction.h"
#include "CanvasTypes.h"
#include "CanvasItem.h"

#define LOCTEXT_NAMESPACE "WorldCreationBlockTool"

UInteractiveTool* UWorldCreationBlockToolBuilder::BuildTool(const FToolBuilderState& SceneState) const
{
	UWorldCreationBlockTool* NewTool = NewObject<UWorldCreationBlockTool>(SceneState.ToolManager);
	NewTool->SetWorld(SceneState.World);
	if (ParentMode) NewTool->SetParentMode(ParentMode);
	return NewTool;
}

UWorldCreationBlockToolProperties::UWorldCreationBlockToolProperties()
{
	bIsCylinder = false;
	Shape = EWorldCreationBlockShape::SquareColumn;
	bAutoFitStoryHeight = true;
	Width = 40;
	Depth = 40;
	Height = 300;
	ZOffset = 0;
	Yaw = 0;
	CylinderSides = 16;
	BlockMaterial = nullptr;
	bEnableGridSnap = true;
	GridSize = 20;
	bShowAnchors = true;
	PlacedCount = 0;
	StatusText = TEXT("点击放置柱/掩体；过梁与掩体支持拖拉两点拉伸长度");
}

void UWorldCreationBlockTool::SetWorld(UWorld* World)
{
	check(World);
	TargetWorld = World;
}

void UWorldCreationBlockTool::SetParentMode(UWorldCreationEditorMode* InMode)
{
	ParentMode = InMode;
}

void UWorldCreationBlockTool::RefreshAnchorsFromWorld()
{
	PersistentAnchors.Empty();
	if (!TargetWorld || !TargetWorld->PersistentLevel) return;

	for (AActor* Actor : TargetWorld->PersistentLevel->Actors)
	{
		if (!Actor || !IsValid(Actor) || Actor->HasAnyFlags(RF_Transient) || Actor->IsTemporarilyHiddenInEditor())
		{
			continue;
		}
		if (const AWorldCreationWallActor* W = Cast<AWorldCreationWallActor>(Actor))
		{
			const FWallParameters& P = W->GetWallParameters();
			if (!ParentMode || P.FloorLevel == ParentMode->ActiveFloorLevel)
			{
				PersistentAnchors.AddUnique(P.StartPoint);
				PersistentAnchors.AddUnique(P.EndPoint);
			}
		}
		else if (const AWorldCreationFloorActor* F = Cast<AWorldCreationFloorActor>(Actor))
		{
			if (!ParentMode || F->GetFloorLevel() == ParentMode->ActiveFloorLevel)
			{
				for (const FVector& V : F->GetVertices())
				{
					PersistentAnchors.AddUnique(V);
				}
			}
		}
		else if (const AWorldCreationBlockActor* B = Cast<AWorldCreationBlockActor>(Actor))
		{
			if (!ParentMode || B->GetFloorLevel() == ParentMode->ActiveFloorLevel)
			{
				PersistentAnchors.AddUnique(B->GetBlockParameters().Location);
			}
		}
	}
}

void UWorldCreationBlockTool::Setup()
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
			HoverPos = SnapPosition(HitPos, bSnappedAnchor);
			bHasHoverPos = true;
			bHasHighlightedAnchor = bSnappedAnchor;
			if (bSnappedAnchor) HighlightedAnchor = HoverPos;
		}
	};
	HoverBehavior->OnUpdateHoverFunc = [this](const FInputDeviceRay& DevicePos) -> bool
	{
		FVector HitPos;
		if (FindRayHit(DevicePos.WorldRay, HitPos).bHit)
		{
			bool bSnappedAnchor = false;
			HoverPos = SnapPosition(HitPos, bSnappedAnchor);
			bHasHoverPos = true;
			bHasHighlightedAnchor = bSnappedAnchor;
			if (bSnappedAnchor) HighlightedAnchor = HoverPos;
		}
		return true;
	};
	HoverBehavior->OnEndHoverFunc = [this]()
	{
		bHasHoverPos = false;
		bHasHighlightedAnchor = false;
	};
	AddInputBehavior(HoverBehavior);

	Properties = NewObject<UWorldCreationBlockToolProperties>(this, TEXT("Block Settings"));
	AddToolPropertySource(Properties);

	if (ParentMode)
	{
		Properties->Shape = ParentMode->SavedBlockShape;
		Properties->bIsCylinder = (Properties->Shape == EWorldCreationBlockShape::RoundColumn);
		Properties->bAutoFitStoryHeight = ParentMode->SavedBlockAutoFitStoryHeight;
		Properties->Width = ParentMode->SavedBlockWidth;
		Properties->Depth = ParentMode->SavedBlockDepth;
		Properties->Height = Properties->bAutoFitStoryHeight &&
			(Properties->Shape == EWorldCreationBlockShape::SquareColumn || Properties->Shape == EWorldCreationBlockShape::RoundColumn)
			? FMath::RoundToInt(ParentMode->StoryHeight)
			: ParentMode->SavedBlockHeight;
		Properties->ZOffset = ParentMode->SavedBlockZOffset;
		Properties->Yaw = ParentMode->SavedBlockYaw;
		Properties->CylinderSides = ParentMode->SavedBlockCylinderSides;
		Properties->BlockMaterial = ParentMode->SavedBlockMaterial;
		Properties->bEnableGridSnap = ParentMode->SavedBlockGridSnap;
		Properties->GridSize = ParentMode->SavedBlockGridSize;
		Properties->bShowAnchors = ParentMode->SavedBlockShowAnchors;
	}

	RefreshAnchorsFromWorld();
}

void UWorldCreationBlockTool::Shutdown(EToolShutdownType ShutdownType)
{
	SyncPropertiesToMode();
	bIsDragging = false;
	UInteractiveTool::Shutdown(ShutdownType);
}

void UWorldCreationBlockTool::SyncPropertiesToMode()
{
	if (!ParentMode || !Properties) return;
	ParentMode->SavedBlockShape = Properties->Shape;
	ParentMode->SavedBlockAutoFitStoryHeight = Properties->bAutoFitStoryHeight;
	ParentMode->SavedBlockWidth = Properties->Width;
	ParentMode->SavedBlockDepth = Properties->Depth;
	ParentMode->SavedBlockHeight = Properties->Height;
	ParentMode->SavedBlockZOffset = Properties->ZOffset;
	ParentMode->SavedBlockYaw = Properties->Yaw;
	ParentMode->SavedBlockCylinderSides = Properties->CylinderSides;
	ParentMode->SavedBlockMaterial = Properties->BlockMaterial;
	ParentMode->SavedBlockGridSnap = Properties->bEnableGridSnap;
	ParentMode->SavedBlockGridSize = Properties->GridSize;
	ParentMode->SavedBlockShowAnchors = Properties->bShowAnchors;
}

void UWorldCreationBlockTool::OnPropertyModified(UObject* PropertySet, FProperty* Property)
{
	if (PropertySet != Properties) return;

	Properties->bIsCylinder = (Properties->Shape == EWorldCreationBlockShape::RoundColumn);
	if (Properties->bAutoFitStoryHeight && ParentMode &&
		(Properties->Shape == EWorldCreationBlockShape::SquareColumn || Properties->Shape == EWorldCreationBlockShape::RoundColumn))
	{
		Properties->Height = FMath::RoundToInt(ParentMode->StoryHeight);
		Properties->ZOffset = 0;
	}
	else if (Properties->Shape == EWorldCreationBlockShape::Beam && ParentMode &&
		Property && Property->GetFName() == GET_MEMBER_NAME_CHECKED(UWorldCreationBlockToolProperties, Shape))
	{
		Properties->Height = FMath::Min(Properties->Height, 60);
		Properties->ZOffset = FMath::Max(0, FMath::RoundToInt(ParentMode->StoryHeight) - Properties->Height);
	}

	SyncPropertiesToMode();
}

void UWorldCreationBlockTool::ApplyPreset(
	EWorldCreationBlockShape Shape,
	int32 InWidth,
	int32 InDepth,
	int32 InHeight,
	int32 InZOffset,
	bool bFitStoryHeight,
	const FString& PresetLabel)
{
	if (!Properties) return;

	Properties->Shape = Shape;
	Properties->bIsCylinder = (Shape == EWorldCreationBlockShape::RoundColumn);
	Properties->bAutoFitStoryHeight = bFitStoryHeight;
	Properties->Width = InWidth;
	Properties->Depth = InDepth;

	if (bFitStoryHeight && ParentMode)
	{
		Properties->Height = FMath::RoundToInt(ParentMode->StoryHeight);
		Properties->ZOffset = 0;
	}
	else if (Shape == EWorldCreationBlockShape::Beam && ParentMode && InZOffset < 0)
	{
		// InZOffset < 0 表示自动贴当前层顶
		Properties->Height = InHeight;
		Properties->ZOffset = FMath::Max(0, FMath::RoundToInt(ParentMode->StoryHeight) - InHeight);
	}
	else
	{
		Properties->Height = InHeight;
		Properties->ZOffset = InZOffset;
	}

	Properties->StatusText = FString::Printf(TEXT("已切换预设：%s"), *PresetLabel);
	SyncPropertiesToMode();
}

void UWorldCreationBlockTool::RotateYaw(int32 DeltaDegrees)
{
	if (!Properties) return;
	int32 NewYaw = (Properties->Yaw + DeltaDegrees) % 360;
	if (NewYaw > 180) NewYaw -= 360;
	if (NewYaw <= -180) NewYaw += 360;
	Properties->Yaw = NewYaw;
	Properties->StatusText = FString::Printf(TEXT("放置朝向角已设为 %d°"), Properties->Yaw);
	SyncPropertiesToMode();
}

void UWorldCreationBlockTool::CancelDragging()
{
	bIsDragging = false;
	if (Properties)
	{
		Properties->StatusText = TEXT("已取消拖拽，点击可重新放置");
	}
}

FInputRayHit UWorldCreationBlockTool::FindRayHit(const FRay& WorldRay, FVector& HitPos) const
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

FVector UWorldCreationBlockTool::SnapPosition(const FVector& RawPos, bool& bOutSnappedAnchor) const
{
	bOutSnappedAnchor = false;
	const float WorkZ = ParentMode ? ParentMode->GetActiveWorkPlaneZ() : RawPos.Z;
	const float TargetZ = (ParentMode && ParentMode->bLockToWorkPlane) ? WorkZ : RawPos.Z;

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
			BestAnchor.Z = TargetZ;
			return BestAnchor;
		}
	}

	FVector Snapped = RawPos;
	if (Properties && Properties->bEnableGridSnap && Properties->GridSize > 0)
	{
		const float G = static_cast<float>(Properties->GridSize);
		Snapped.X = FMath::RoundToFloat(Snapped.X / G) * G;
		Snapped.Y = FMath::RoundToFloat(Snapped.Y / G) * G;
	}
	Snapped.Z = TargetZ;
	return Snapped;
}

FBlockParameters UWorldCreationBlockTool::BuildCurrentPreviewParams() const
{
	FBlockParameters Params;
	if (!Properties) return Params;

	Params.Shape = Properties->Shape;
	Params.Width = static_cast<float>(Properties->Width);
	Params.Depth = static_cast<float>(Properties->Depth);
	Params.Height = static_cast<float>(Properties->Height);
	Params.ZOffset = static_cast<float>(Properties->ZOffset);
	Params.Yaw = static_cast<float>(Properties->Yaw);
	Params.CylinderSides = Properties->CylinderSides;
	Params.BlockMaterial = Properties->BlockMaterial;
	Params.FloorLevel = ParentMode ? ParentMode->ActiveFloorLevel : 0;

	if (Properties->bAutoFitStoryHeight && ParentMode &&
		(Params.Shape == EWorldCreationBlockShape::SquareColumn || Params.Shape == EWorldCreationBlockShape::RoundColumn))
	{
		Params.Height = ParentMode->StoryHeight;
		Params.ZOffset = 0.0f;
	}

	if (bIsDragging)
	{
		const FVector Delta = DragEndPos - DragStartPos;
		const float DragDist = FVector::Dist2D(DragStartPos, DragEndPos);
		if (DragDist >= 25.0f &&
			(Params.Shape == EWorldCreationBlockShape::Beam || Params.Shape == EWorldCreationBlockShape::CoverBox))
		{
			Params.Location = (DragStartPos + DragEndPos) * 0.5f;
			Params.Width = DragDist;
			Params.Yaw = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
		}
		else if (DragDist >= 25.0f &&
			(Params.Shape == EWorldCreationBlockShape::SquareColumn || Params.Shape == EWorldCreationBlockShape::RoundColumn))
		{
			Params.Location = DragStartPos;
			Params.Yaw = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
		}
		else
		{
			Params.Location = DragStartPos;
		}
	}
	else
	{
		Params.Location = HoverPos;
	}

	return Params;
}

void UWorldCreationBlockTool::SpawnBlock(const FBlockParameters& Params)
{
	if (!TargetWorld) return;

	FScopedTransaction Transaction(LOCTEXT("PlaceBlockTransaction", "放置结构柱/过梁/掩体"));

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AWorldCreationBlockActor* NewBlock = nullptr;
	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		NewBlock = TargetWorld->SpawnActor<AWorldCreationBlockActor>(
			AWorldCreationBlockActor::StaticClass(),
			FVector::ZeroVector,
			FRotator::ZeroRotator,
			SpawnParams);
		if (NewBlock)
		{
			NewBlock->Modify();
			NewBlock->SetBlockParameters(Params);
		}
	}

	if (NewBlock)
	{
		UWorldCreationEditorMode::RebuildBuildActorMesh(NewBlock);

		FString Prefix = TEXT("Column");
		if (Params.Shape == EWorldCreationBlockShape::RoundColumn) Prefix = TEXT("RoundColumn");
		else if (Params.Shape == EWorldCreationBlockShape::Beam) Prefix = TEXT("Beam");
		else if (Params.Shape == EWorldCreationBlockShape::CoverBox) Prefix = TEXT("Cover");

		if (Properties)
		{
			Properties->PlacedCount++;
			NewBlock->SetActorLabel(FString::Printf(TEXT("%s_%d"), *Prefix, Properties->PlacedCount));
			Properties->StatusText = FString::Printf(TEXT("已放置 %s (%.0f×%.0f×%.0f cm)"), *NewBlock->GetActorLabel(), Params.Width, Params.Depth, Params.Height);
		}
		if (ParentMode) ParentMode->AssignWorldCreationFolder(NewBlock);
		RefreshAnchorsFromWorld();
	}
}

FInputRayHit UWorldCreationBlockTool::CanBeginClickDragSequence(const FInputDeviceRay& PressPos)
{
	FVector Temp;
	return FindRayHit(PressPos.WorldRay, Temp);
}

void UWorldCreationBlockTool::OnClickPress(const FInputDeviceRay& PressPos)
{
	FVector HitPos;
	if (!FindRayHit(PressPos.WorldRay, HitPos).bHit) return;

	bool bSnappedAnchor = false;
	const FVector Snapped = SnapPosition(HitPos, bSnappedAnchor);
	DragStartPos = Snapped;
	DragEndPos = Snapped;
	HoverPos = Snapped;
	bHasHoverPos = true;
	bIsDragging = true;
}

void UWorldCreationBlockTool::OnClickDrag(const FInputDeviceRay& DragPos)
{
	if (!bIsDragging) return;
	FVector HitPos;
	if (!FindRayHit(DragPos.WorldRay, HitPos).bHit) return;

	bool bSnappedAnchor = false;
	DragEndPos = SnapPosition(HitPos, bSnappedAnchor);
	bHasHighlightedAnchor = bSnappedAnchor;
	if (bSnappedAnchor) HighlightedAnchor = DragEndPos;
}

void UWorldCreationBlockTool::OnClickRelease(const FInputDeviceRay& ReleasePos)
{
	if (!bIsDragging) return;
	FVector HitPos;
	if (FindRayHit(ReleasePos.WorldRay, HitPos).bHit)
	{
		bool bSnappedAnchor = false;
		DragEndPos = SnapPosition(HitPos, bSnappedAnchor);
	}

	const FBlockParameters FinalParams = BuildCurrentPreviewParams();
	bIsDragging = false;
	SpawnBlock(FinalParams);
}

void UWorldCreationBlockTool::OnTerminateDragSequence()
{
	bIsDragging = false;
}

void UWorldCreationBlockTool::DrawBlockWireframe(FPrimitiveDrawInterface* PDI, const FBlockParameters& Params, const FColor& Color, float Thickness) const
{
	const FTransform Xform(
		FRotator(0.0f, Params.Yaw, 0.0f),
		FVector(Params.Location.X, Params.Location.Y, Params.Location.Z + Params.ZOffset));
	const float HX = Params.Width * 0.5f;
	const float HY = Params.Depth * 0.5f;
	const float H = Params.Height;

	if (Params.Shape == EWorldCreationBlockShape::RoundColumn)
	{
		const int32 Segs = FMath::Clamp(Params.CylinderSides, 8, 32);
		for (int32 i = 0; i < Segs; ++i)
		{
			const float A0 = (2.0f * PI * i) / Segs;
			const float A1 = (2.0f * PI * (i + 1)) / Segs;
			const FVector B0 = Xform.TransformPosition(FVector(HX * FMath::Cos(A0), HY * FMath::Sin(A0), 0.0f));
			const FVector B1 = Xform.TransformPosition(FVector(HX * FMath::Cos(A1), HY * FMath::Sin(A1), 0.0f));
			const FVector T0 = Xform.TransformPosition(FVector(HX * FMath::Cos(A0), HY * FMath::Sin(A0), H));
			const FVector T1 = Xform.TransformPosition(FVector(HX * FMath::Cos(A1), HY * FMath::Sin(A1), H));
			PDI->DrawLine(B0, B1, Color, SDPG_Foreground, Thickness, 0.0f, true);
			PDI->DrawLine(T0, T1, Color, SDPG_Foreground, Thickness, 0.0f, true);
			if (i % FMath::Max(1, Segs / 4) == 0)
			{
				PDI->DrawLine(B0, T0, Color, SDPG_Foreground, Thickness, 0.0f, true);
			}
		}
		return;
	}

	const FVector B[4] = {
		Xform.TransformPosition(FVector(-HX, -HY, 0.0f)),
		Xform.TransformPosition(FVector( HX, -HY, 0.0f)),
		Xform.TransformPosition(FVector( HX,  HY, 0.0f)),
		Xform.TransformPosition(FVector(-HX,  HY, 0.0f))
	};
	const FVector T[4] = {
		Xform.TransformPosition(FVector(-HX, -HY, H)),
		Xform.TransformPosition(FVector( HX, -HY, H)),
		Xform.TransformPosition(FVector( HX,  HY, H)),
		Xform.TransformPosition(FVector(-HX,  HY, H))
	};

	for (int32 i = 0; i < 4; ++i)
	{
		const int32 Next = (i + 1) % 4;
		PDI->DrawLine(B[i], B[Next], Color, SDPG_Foreground, Thickness, 0.0f, true);
		PDI->DrawLine(T[i], T[Next], Color, SDPG_Foreground, Thickness, 0.0f, true);
		PDI->DrawLine(B[i], T[i], Color, SDPG_Foreground, Thickness, 0.0f, true);
	}
}

void UWorldCreationBlockTool::Render(IToolsContextRenderAPI* RenderAPI)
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

	if (bHasHoverPos || bIsDragging)
	{
		const FBlockParameters PreviewParams = BuildCurrentPreviewParams();
		const FColor WireColor = bIsDragging ? FColor(80, 255, 160) : FColor(80, 200, 255);
		DrawBlockWireframe(PDI, PreviewParams, WireColor, 2.5f);

		if (bIsDragging && FVector::Dist2D(DragStartPos, DragEndPos) >= 25.0f)
		{
			PDI->DrawLine(DragStartPos, DragEndPos, FColor::Yellow, SDPG_Foreground, 2.0f, 0.0f, true);
		}
	}
}

void UWorldCreationBlockTool::DrawHUD(FCanvas* Canvas, IToolsContextRenderAPI* RenderAPI)
{
	if (!Canvas || !RenderAPI || (!bHasHoverPos && !bIsDragging)) return;

	const FSceneView* View = RenderAPI->GetSceneView();
	if (!View) return;

	const FBlockParameters P = BuildCurrentPreviewParams();
	const FVector LabelPos(P.Location.X, P.Location.Y, P.Location.Z + P.ZOffset + P.Height + 18.0f);
	FVector2D ScreenPos;
	if (View->WorldToPixel(LabelPos, ScreenPos))
	{
		const FString Text = FString::Printf(TEXT("%.0f × %.0f × %.0f cm"), P.Width, P.Depth, P.Height);
		FCanvasTextItem TextItem(ScreenPos, FText::FromString(Text), GEngine->GetSmallFont(), FLinearColor::White);
		TextItem.EnableShadow(FLinearColor::Black);
		Canvas->DrawItem(TextItem);
	}
}

#undef LOCTEXT_NAMESPACE
