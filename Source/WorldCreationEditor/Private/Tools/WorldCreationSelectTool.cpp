// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationSelectTool.h"
#include "WorldCreationEditorMode.h"
#include "WorldCreationWallActor.h"
#include "WorldCreationStairActor.h"
#include "WorldCreationRampActor.h"
#include "WorldCreationFloorActor.h"
#include "WorldCreationBlockActor.h"
#include "WorldCreationRailingActor.h"
#include "WorldCreationRoofActor.h"
#include "WorldCreationMeshBuilder.h"
#include "WorldCreationMeshBaker.h"
#include "WorldCreationArchitectureSolver.h"
#include "WorldCreationSubsystem.h"
#include "DesktopPlatformModule.h"
#include "IDesktopPlatform.h"
#include "InteractiveToolManager.h"
#include "ToolBuilderUtil.h"
#include "BaseBehaviors/ClickDragBehavior.h"
#include "BaseBehaviors/MouseHoverBehavior.h"
#include "BaseBehaviors/MouseWheelBehavior.h"
#include "BaseGizmos/CombinedTransformGizmo.h"
#include "BaseGizmos/TransformProxy.h"
#include "BaseGizmos/TransformGizmoUtil.h"
#include "Framework/Application/SlateApplication.h"

#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "Engine/HitResult.h"
#include "EngineUtils.h"
#include "Editor.h"
#include "ScopedTransaction.h"
#include "Engine/Engine.h"
#include "SceneManagement.h"
#include "CanvasTypes.h"
#include "CanvasItem.h"
#include "LevelEditorViewport.h"
#include "SceneView.h"

#define LOCTEXT_NAMESPACE "WorldCreationSelectTool"

//////////////////////////////////////////////////////////////////////////
// ToolBuilder
//////////////////////////////////////////////////////////////////////////

UInteractiveTool* UWorldCreationSelectToolBuilder::BuildTool(const FToolBuilderState& SceneState) const
{
	UWorldCreationSelectTool* NewTool = NewObject<UWorldCreationSelectTool>(SceneState.ToolManager);
	NewTool->SetWorld(SceneState.World);
	if (ParentMode) NewTool->SetParentMode(ParentMode);
	return NewTool;
}

//////////////////////////////////////////////////////////////////////////
// ToolProperties
//////////////////////////////////////////////////////////////////////////

UWorldCreationSelectToolProperties::UWorldCreationSelectToolProperties()
{
	bHasWallSelected = false;
	bHasStairSelected = false;
	bHasRampSelected = false;
	bHasFloorSelected = false;
	bHasBlockSelected = false;
	bHasRailingSelected = false;
	bHasAnySelected = false;
	bSelectedWallIsCurved = false;

	WallHeight = 300; WallThickness = 20; WallMaterial = nullptr;
	WallOuterMaterial = nullptr; WallInnerMaterial = nullptr; WallFrameMaterial = nullptr; WallLeafMaterial = nullptr;
	bWallIsCurved = false; WallCurveArcOffset = 0; WallArcSegments = 16;
	FloorThickness = 20; FloorHeight = 0; FloorMaterial = nullptr;
	bShowAnchors = true; CloseThreshold = 50;
	bEnableLengthSnap = false; SnapLength = 100;
	bDoorMode = false; SelectedOpeningIndex = -1;
	OpeningShape = EWallOpeningShape::Rectangle;
	OpeningArchSegments = 12;
	OpeningWidth = 90; OpeningHeight = 210; OpeningZOffset = 0;
	bOpeningGenerateFrame = false; OpeningFrameThickness = 6; OpeningFrameDepthOffset = 3;
	OpeningFillType = EWallOpeningFillType::None;
	OpeningDoorOpenAngle = 45; bOpeningFlipDoorSwing = false; bOpeningFillHasCollision = false;
	ArrayCopyCount = 3; ArrayOffsetX = 200; ArrayOffsetY = 0; ArrayOffsetZ = 0;
	WallLength = 0.0f; SelectedBuildName = TEXT("无"); SelectedCount = 0;
	StatusText = TEXT("点击/拖框选中（Shift 加选 / Ctrl+D 复制 / Delete 删除 / Ctrl+Z 撤回）");
}

//////////////////////////////////////////////////////////////////////////
// Tool
//////////////////////////////////////////////////////////////////////////

void UWorldCreationSelectTool::SetWorld(UWorld* World)
{
	check(World);
	TargetWorld = World;
}

void UWorldCreationSelectTool::SetParentMode(UWorldCreationEditorMode* InMode) { ParentMode = InMode; }

void UWorldCreationSelectTool::Setup()
{
	UInteractiveTool::Setup();

	UClickDragInputBehavior* ClickDragBehavior = NewObject<UClickDragInputBehavior>();
	ClickDragBehavior->Initialize(this);
	AddInputBehavior(ClickDragBehavior);

	// 修饰键 + 滚轮：Ctrl 调整选中墙体厚度/楼梯宽度，Shift 调整高度（固定步长 10 cm）
	UMouseWheelInputBehavior* WheelBehavior = NewObject<UMouseWheelInputBehavior>();
	WheelBehavior->Initialize(this);
	WheelBehavior->ModifierCheckFunc = [](const FInputDeviceState& InputState)
	{
		return InputState.bCtrlKeyDown || InputState.bShiftKeyDown;
	};
	AddInputBehavior(WheelBehavior);

	ULocalMouseHoverBehavior* HoverBehavior = NewObject<ULocalMouseHoverBehavior>();
	HoverBehavior->Initialize();
	HoverBehavior->BeginHitTestFunc = [this](const FInputDeviceRay& PressPos) -> FInputRayHit
	{
		FVector Temp;
		return FindRayHit(PressPos.WorldRay, Temp);
	};

	auto UpdateHover = [this](const FInputDeviceRay& DevicePos)
	{
		FVector HitPos;
		FInputRayHit Hit = FindRayHit(DevicePos.WorldRay, HitPos);
		bHasHighlightedAnchor = false;
		bHasPreviewOpening = false;
		PreviewOpeningWall = nullptr;
		HoveredFloorVertexIndex = INDEX_NONE;
		HoveredFloorEdgeIndex = INDEX_NONE;

		if (Hit.bHit)
		{
			// 选中单个楼板时，优先检测其顶点与边中点悬停
			if (SelectedFloor && SelectedActors.Num() == 1 && !Properties->bDoorMode)
			{
				const TArray<FVector>& Verts = SelectedFloor->GetVertices();
				const float TopZ = SelectedFloor->GetFloorParameters().Height;
				const float Threshold = FMath::Max(25.0f, static_cast<float>(Properties->CloseThreshold) * 0.7f);

				for (int32 i = 0; i < Verts.Num(); ++i)
				{
					const FVector VTop(Verts[i].X, Verts[i].Y, TopZ);
					if (FVector::Dist(HitPos, VTop) < Threshold)
					{
						HoveredFloorVertexIndex = i;
						break;
					}
				}

				if (HoveredFloorVertexIndex == INDEX_NONE && Verts.Num() >= 3)
				{
					for (int32 i = 0; i < Verts.Num(); ++i)
					{
						const FVector& A = Verts[i];
						const FVector& B = Verts[(i + 1) % Verts.Num()];
						const FVector Mid((A.X + B.X) * 0.5f, (A.Y + B.Y) * 0.5f, TopZ);
						if (FVector::Dist(HitPos, Mid) < Threshold)
						{
							HoveredFloorEdgeIndex = i;
							break;
						}
					}
				}
			}

			if (Properties->bShowAnchors && HoveredFloorVertexIndex == INDEX_NONE && HoveredFloorEdgeIndex == INDEX_NONE)
			{
				FVector MatchedAnchor;
				if (FindAnchorNear(HitPos, static_cast<float>(Properties->CloseThreshold), MatchedAnchor))
				{
					HighlightedAnchor = MatchedAnchor;
					bHasHighlightedAnchor = true;
				}
			}

			if (Properties->bDoorMode && !bHasHighlightedAnchor)
			{
				AWorldCreationWallActor* HitWall = nullptr;
				FInputRayHit WallHit = FindWallHit(DevicePos.WorldRay, HitWall);
				if (WallHit.bHit && HitWall)
				{
					const float WallArcLen = HitWall->GetWallArcLength();
					float StartDist = ComputePosAlongWall(HitWall, HitPos);
					const float HalfOpW = static_cast<float>(Properties->OpeningWidth) * 0.5f;
					StartDist = FMath::Clamp(StartDist, HalfOpW, FMath::Max(HalfOpW, WallArcLen - HalfOpW));
					PreviewOpeningPos = StartDist;
					PreviewOpeningWall = HitWall;
					bHasPreviewOpening = true;
				}
			}
		}
	};

	HoverBehavior->OnBeginHoverFunc = UpdateHover;
	HoverBehavior->OnUpdateHoverFunc = [UpdateHover](const FInputDeviceRay& DevicePos) -> bool
	{
		UpdateHover(DevicePos);
		return true;
	};
	HoverBehavior->OnEndHoverFunc = [this]()
	{
		bHasHighlightedAnchor = false;
		bHasPreviewOpening = false;
		PreviewOpeningWall = nullptr;
		HoveredFloorVertexIndex = INDEX_NONE;
		HoveredFloorEdgeIndex = INDEX_NONE;
	};
	AddInputBehavior(HoverBehavior);

	Properties = NewObject<UWorldCreationSelectToolProperties>(this, "Select Settings");
	AddToolPropertySource(Properties);

	if (ParentMode)
	{
		Properties->bShowAnchors = ParentMode->SavedSelectShowAnchors;
		Properties->bEnableLengthSnap = ParentMode->SavedSelectEnableLengthSnap;
		Properties->SnapLength = ParentMode->SavedSelectSnapLength;
		Properties->bDoorMode = ParentMode->SavedSelectDoorMode;
		Properties->OpeningWidth = ParentMode->SavedSelectOpeningWidth;
		Properties->OpeningHeight = ParentMode->SavedSelectOpeningHeight;
		Properties->OpeningZOffset = ParentMode->SavedSelectOpeningZOffset;
		Properties->OpeningShape = ParentMode->SavedSelectOpeningShape;
		Properties->OpeningArchSegments = ParentMode->SavedSelectOpeningArchSegments;
		Properties->bOpeningGenerateFrame = ParentMode->SavedSelectOpeningGenerateFrame;
		Properties->OpeningFrameThickness = ParentMode->SavedSelectOpeningFrameThickness;
		Properties->OpeningFrameDepthOffset = ParentMode->SavedSelectOpeningFrameDepthOffset;
		Properties->OpeningFillType = ParentMode->SavedSelectOpeningFillType;
		Properties->OpeningDoorOpenAngle = ParentMode->SavedSelectOpeningDoorOpenAngle;
		Properties->bOpeningFlipDoorSwing = ParentMode->SavedSelectOpeningFlipDoorSwing;
		Properties->bOpeningFillHasCollision = ParentMode->SavedSelectOpeningFillHasCollision;
	}

	DeselectAll();
	RefreshAnchors();

	PostUndoRedoHandle = FEditorDelegates::PostUndoRedo.AddUObject(this, &UWorldCreationSelectTool::OnPostUndoRedo);
}

void UWorldCreationSelectTool::Shutdown(EToolShutdownType ShutdownType)
{
	EndActiveDragTransactions(true);
	if (PostUndoRedoHandle.IsValid())
	{
		FEditorDelegates::PostUndoRedo.Remove(PostUndoRedoHandle);
		PostUndoRedoHandle.Reset();
	}
	DestroyTransformGizmo();
	UInteractiveTool::Shutdown(ShutdownType);
}

void UWorldCreationSelectTool::EndActiveDragTransactions(bool bCancel)
{
	if (GEditor)
	{
		auto FinishTx = [bCancel](int32& TxIdx)
		{
			if (TxIdx != INDEX_NONE)
			{
				if (bCancel) GEditor->CancelTransaction(TxIdx);
				else GEditor->EndTransaction();
				TxIdx = INDEX_NONE;
			}
		};
		FinishTx(ActiveAnchorTransactionIndex);
		FinishTx(ActiveFloorVertexTransactionIndex);
		FinishTx(ActiveOpeningTransactionIndex);
		FinishTx(ActiveGizmoTransactionIndex);
	}
	bIsDraggingAnchor = false;
	bIsDraggingFloorVertex = false;
	bIsDraggingOpening = false;
	FlushDeferredCollision(true);
}

void UWorldCreationSelectTool::BeginCollisionDefer(AActor* Actor)
{
	if (!bCollisionDeferred)
	{
		FWorldCreationMeshBuilder::SetCollisionDeferred(true);
		bCollisionDeferred = true;
		CollisionDeferredActors.Reset();
	}
	if (Actor && IsValid(Actor))
	{
		CollisionDeferredActors.AddUnique(Actor);
	}
}

void UWorldCreationSelectTool::FlushDeferredCollision(bool bRebuildAffected)
{
	if (!bCollisionDeferred)
	{
		return;
	}
	bCollisionDeferred = false;
	FWorldCreationMeshBuilder::SetCollisionDeferred(false);

	TArray<TWeakObjectPtr<AActor>> Actors = MoveTemp(CollisionDeferredActors);
	CollisionDeferredActors.Reset();
	if (!bRebuildAffected)
	{
		return;
	}
	for (const TWeakObjectPtr<AActor>& ActorPtr : Actors)
	{
		UWorldCreationEditorMode::RebuildBuildActorMesh(ActorPtr.Get());
	}
}

void UWorldCreationSelectTool::OnPostUndoRedo()
{
	SelectedActors.RemoveAll([](const TObjectPtr<AActor>& Ptr) { return !IsValid(Ptr.Get()); });
	UpdateSelectionState();
	if (SelectedWall && !SelectedWall->GetOpenings().IsValidIndex(Properties->SelectedOpeningIndex))
	{
		Properties->SelectedOpeningIndex = -1;
	}
	if (SelectedFloor && !SelectedFloor->GetVertices().IsValidIndex(SelectedFloorVertexIndex))
	{
		SelectedFloorVertexIndex = INDEX_NONE;
	}
	RefreshAnchors();
}

void UWorldCreationSelectTool::UpdateTransformGizmo()
{
	DestroyTransformGizmo();

	// 仅在单选时显示 Transform Gizmo，避免多选时单枢轴误操作
	if (SelectedActors.Num() != 1 || !SelectedActor || !IsValid(SelectedActor))
	{
		return;
	}

	UInteractiveToolManager* ToolMgr = GetToolManager();
	if (!ToolMgr)
	{
		return;
	}

	TransformProxy = NewObject<UTransformProxy>(this);
	TransformProxy->SetTransform(SelectedActor->GetActorTransform());

	TransformProxy->OnBeginTransformEdit.AddUObject(this, &UWorldCreationSelectTool::OnBeginGizmoTransformEdit);
	TransformProxy->OnTransformChanged.AddUObject(this, &UWorldCreationSelectTool::OnGizmoTransformChanged);
	TransformProxy->OnEndTransformEdit.AddUObject(this, &UWorldCreationSelectTool::OnEndGizmoTransformEdit);

	TransformGizmo = UE::TransformGizmoUtil::CreateCustomTransformGizmo(
		ToolMgr,
		ETransformGizmoSubElements::TranslateRotateUniformScale,
		this,
		TEXT("WorldCreationSelectToolGizmo")
	);

	if (TransformGizmo)
	{
		TransformGizmo->SetActiveTarget(TransformProxy, ToolMgr);
	}
}

void UWorldCreationSelectTool::OnBeginGizmoTransformEdit(UTransformProxy* Proxy)
{
	if (!SelectedActor || !IsValid(SelectedActor) || !GEditor) return;

	if (ActiveGizmoTransactionIndex == INDEX_NONE)
	{
		ActiveGizmoTransactionIndex = GEditor->BeginTransaction(LOCTEXT("GizmoMoveActor", "变换建筑构件"));
	}
	SelectedActor->Modify();
	BeginCollisionDefer(SelectedActor);
}

void UWorldCreationSelectTool::OnGizmoTransformChanged(UTransformProxy* Proxy, FTransform Transform)
{
	if (!SelectedActor || !IsValid(SelectedActor)) return;
	// 锚点/顶点/门洞拖拽期间会同步 TransformProxy 以更新 Gizmo 位置，不应回写参数打断当前拖拽
	if (bIsDraggingAnchor || bIsDraggingFloorVertex || bIsDraggingOpening) return;

	SelectedActor->Modify();
	SelectedActor->SetActorTransform(Transform);

	if (AWorldCreationWallActor* Wall = Cast<AWorldCreationWallActor>(SelectedActor))
	{
		Wall->SyncParametersFromActorTransform();
	}
	else if (AWorldCreationStairActor* Stair = Cast<AWorldCreationStairActor>(SelectedActor))
	{
		Stair->SyncParametersFromActorTransform();
	}
	else if (AWorldCreationRampActor* Ramp = Cast<AWorldCreationRampActor>(SelectedActor))
	{
		Ramp->SyncParametersFromActorTransform();
	}
	else if (AWorldCreationFloorActor* Floor = Cast<AWorldCreationFloorActor>(SelectedActor))
	{
		Floor->SyncParametersFromActorTransform();
	}
	else if (AWorldCreationBlockActor* Block = Cast<AWorldCreationBlockActor>(SelectedActor))
	{
		Block->SyncParametersFromActorTransform();
	}
	else if (AWorldCreationRailingActor* Railing = Cast<AWorldCreationRailingActor>(SelectedActor))
	{
		Railing->SyncParametersFromActorTransform();
	}
	else if (AWorldCreationRoofActor* Roof = Cast<AWorldCreationRoofActor>(SelectedActor))
	{
		Roof->SyncParametersFromActorTransform();
	}

	SyncParamsFromSelectedActor();
}

void UWorldCreationSelectTool::OnEndGizmoTransformEdit(UTransformProxy* Proxy)
{
	TArray<AWorldCreationWallActor*> WallTargets;
	if (AWorldCreationWallActor* Wall = Cast<AWorldCreationWallActor>(SelectedActor))
	{
		WallTargets.Add(Wall);
	}

	// 结束碰撞延后状态，再完整重建受影响的构件（恢复碰撞 + 刷新斜切）
	FlushDeferredCollision(false);
	if (WallTargets.Num() > 0)
	{
		if (TargetWorld)
		{
			AWorldCreationWallActor::UpdateWallsAndNeighborsBatch(WallTargets, TargetWorld);
		}
		else
		{
			WallTargets[0]->RebuildMesh();
		}
	}
	else if (SelectedActor && IsValid(SelectedActor))
	{
		UWorldCreationEditorMode::RebuildBuildActorMesh(SelectedActor);
	}

	if (GEditor && ActiveGizmoTransactionIndex != INDEX_NONE)
	{
		GEditor->EndTransaction();
		ActiveGizmoTransactionIndex = INDEX_NONE;
	}
	RefreshAnchors();
}

void UWorldCreationSelectTool::DestroyTransformGizmo()
{
	if (TransformGizmo)
	{
		if (UInteractiveToolManager* ToolMgr = GetToolManager())
		{
			if (UInteractiveGizmoManager* GizmoMgr = ToolMgr->GetPairedGizmoManager())
			{
				GizmoMgr->DestroyGizmo(TransformGizmo);
			}
		}
		TransformGizmo = nullptr;
	}
	if (TransformProxy)
	{
		TransformProxy->OnBeginTransformEdit.RemoveAll(this);
		TransformProxy->OnTransformChanged.RemoveAll(this);
		TransformProxy->OnEndTransformEdit.RemoveAll(this);
		TransformProxy = nullptr;
	}
}

void UWorldCreationSelectTool::RefreshAnchors()
{
	PersistentAnchors.Reset();
	if (!TargetWorld || !TargetWorld->PersistentLevel)
	{
		return;
	}

	// TSet 去重避免 AddUnique 的 O(V²) 比较
	TSet<FVector> SeenAnchors;
	auto AddAnchor = [this, &SeenAnchors](const FVector& Anchor)
	{
		if (!SeenAnchors.Contains(Anchor))
		{
			SeenAnchors.Add(Anchor);
			PersistentAnchors.Add(Anchor);
		}
	};

	for (AActor* Actor : TargetWorld->PersistentLevel->Actors)
	{
		if (!Actor || !IsValid(Actor) || Actor->HasAnyFlags(RF_Transient) || Actor->IsTemporarilyHiddenInEditor())
		{
			continue;
		}
		if (AWorldCreationWallActor* W = Cast<AWorldCreationWallActor>(Actor))
		{
			const FWallParameters& P = W->GetWallParameters();
			AddAnchor(P.StartPoint);
			AddAnchor(P.EndPoint);
		}
		else if (AWorldCreationStairActor* S = Cast<AWorldCreationStairActor>(Actor))
		{
			const FStairParameters& P = S->GetStairParameters();
			AddAnchor(P.StartPoint);
			AddAnchor(P.EndPoint);
		}
		else if (AWorldCreationRampActor* R = Cast<AWorldCreationRampActor>(Actor))
		{
			const FRampParameters& P = R->GetRampParameters();
			AddAnchor(P.StartPoint);
			AddAnchor(P.EndPoint);
		}
		else if (AWorldCreationFloorActor* F = Cast<AWorldCreationFloorActor>(Actor))
		{
			for (const FVector& V : F->GetVertices())
			{
				AddAnchor(V);
			}
		}
		else if (AWorldCreationRailingActor* Rl = Cast<AWorldCreationRailingActor>(Actor))
		{
			const FRailingParameters& P = Rl->GetRailingParameters();
			AddAnchor(P.StartPoint);
			AddAnchor(P.EndPoint);
		}
	}
	RebuildAnchorGrid();
}

void UWorldCreationSelectTool::RebuildAnchorGrid()
{
	AnchorGrid.Reset();
	constexpr float CellSize = 200.0f;
	for (int32 i = 0; i < PersistentAnchors.Num(); ++i)
	{
		const FVector& P = PersistentAnchors[i];
		const FIntPoint Cell(FMath::FloorToInt(P.X / CellSize), FMath::FloorToInt(P.Y / CellSize));
		AnchorGrid.FindOrAdd(Cell).Add(i);
	}
}

bool UWorldCreationSelectTool::FindAnchorNear(const FVector& Pos, float Radius, FVector& OutAnchor) const
{
	if (PersistentAnchors.Num() == 0 || Radius <= 0.0f)
	{
		return false;
	}
	constexpr float CellSize = 200.0f;
	const int32 CellRadius = FMath::Max(1, FMath::CeilToInt(Radius / CellSize));
	const FIntPoint Center(FMath::FloorToInt(Pos.X / CellSize), FMath::FloorToInt(Pos.Y / CellSize));
	const float RadiusSq = Radius * Radius;
	int32 BestIdx = INDEX_NONE;
	float BestDistSq = RadiusSq;
	for (int32 Dy = -CellRadius; Dy <= CellRadius; ++Dy)
	{
		for (int32 Dx = -CellRadius; Dx <= CellRadius; ++Dx)
		{
			const TArray<int32>* Bucket = AnchorGrid.Find(FIntPoint(Center.X + Dx, Center.Y + Dy));
			if (!Bucket)
			{
				continue;
			}
			for (int32 Idx : *Bucket)
			{
				if (!PersistentAnchors.IsValidIndex(Idx))
				{
					continue;
				}
				const float DistSq = FVector::DistSquared(Pos, PersistentAnchors[Idx]);
				if (DistSq < BestDistSq)
				{
					BestDistSq = DistSq;
					BestIdx = Idx;
				}
			}
		}
	}
	if (BestIdx != INDEX_NONE)
	{
		OutAnchor = PersistentAnchors[BestIdx];
		return true;
	}
	return false;
}

void UWorldCreationSelectTool::UpdateSelectionState()
{
	SelectedActors.RemoveAll([](const TObjectPtr<AActor>& Ptr) { return !IsValid(Ptr.Get()); });

	SelectedWall = nullptr;
	SelectedStair = nullptr;
	SelectedRamp = nullptr;
	SelectedFloor = nullptr;
	SelectedBlock = nullptr;
	SelectedRailing = nullptr;
	SelectedRoof = nullptr;
	SelectedActor = SelectedActors.Num() > 0 ? SelectedActors.Last().Get() : nullptr;
	SelectedType = EBuildActorType::None;

	bool bHasWall = false;
	bool bHasStair = false;
	bool bHasRamp = false;
	bool bHasFloor = false;
	bool bHasBlock = false;
	bool bHasRailing = false;
	bool bHasRoof = false;

	for (const TObjectPtr<AActor>& Ptr : SelectedActors)
	{
		AActor* Act = Ptr.Get();
		if (AWorldCreationWallActor* W = Cast<AWorldCreationWallActor>(Act)) { bHasWall = true; SelectedWall = W; }
		else if (AWorldCreationStairActor* S = Cast<AWorldCreationStairActor>(Act)) { bHasStair = true; SelectedStair = S; }
		else if (AWorldCreationRampActor* R = Cast<AWorldCreationRampActor>(Act)) { bHasRamp = true; SelectedRamp = R; }
		else if (AWorldCreationFloorActor* F = Cast<AWorldCreationFloorActor>(Act)) { bHasFloor = true; SelectedFloor = F; }
		else if (AWorldCreationBlockActor* B = Cast<AWorldCreationBlockActor>(Act)) { bHasBlock = true; SelectedBlock = B; }
		else if (AWorldCreationRailingActor* Rl = Cast<AWorldCreationRailingActor>(Act)) { bHasRailing = true; SelectedRailing = Rl; }
		else if (AWorldCreationRoofActor* Rf = Cast<AWorldCreationRoofActor>(Act)) { bHasRoof = true; SelectedRoof = Rf; }
	}

	if (Cast<AWorldCreationWallActor>(SelectedActor)) SelectedType = EBuildActorType::Wall;
	else if (Cast<AWorldCreationStairActor>(SelectedActor)) SelectedType = EBuildActorType::Stair;
	else if (Cast<AWorldCreationRampActor>(SelectedActor)) SelectedType = EBuildActorType::Ramp;
	else if (Cast<AWorldCreationFloorActor>(SelectedActor)) SelectedType = EBuildActorType::Floor;
	else if (Cast<AWorldCreationBlockActor>(SelectedActor)) SelectedType = EBuildActorType::Block;
	else if (Cast<AWorldCreationRailingActor>(SelectedActor)) SelectedType = EBuildActorType::Railing;
	else if (Cast<AWorldCreationRoofActor>(SelectedActor)) SelectedType = EBuildActorType::Roof;

	if (Properties)
	{
		Properties->bHasWallSelected = bHasWall;
		Properties->bHasStairSelected = bHasStair;
		Properties->bHasRampSelected = bHasRamp;
		Properties->bHasFloorSelected = bHasFloor;
		Properties->bHasBlockSelected = bHasBlock;
		Properties->bHasRailingSelected = bHasRailing;
		Properties->bHasRoofSelected = bHasRoof;
		Properties->bHasAnySelected = SelectedActors.Num() > 0;
		Properties->bSelectedWallIsCurved = (SelectedWall != nullptr && SelectedWall->IsCurvedWall());
		Properties->SelectedCount = SelectedActors.Num();

		if (SelectedActors.Num() == 0)
		{
			Properties->SelectedBuildName = TEXT("无");
			Properties->SelectedOpeningIndex = -1;
			SelectedFloorVertexIndex = INDEX_NONE;
		}
		else if (SelectedActors.Num() == 1 && SelectedActor)
		{
			Properties->SelectedBuildName = SelectedActor->GetActorLabel();
		}
		else
		{
			Properties->SelectedBuildName = FString::Printf(TEXT("已多选 %d 个构件"), SelectedActors.Num());
			Properties->SelectedOpeningIndex = -1;
			SelectedFloorVertexIndex = INDEX_NONE;
		}
	}

	SyncParamsFromSelectedActor();
	UpdateTransformGizmo();
}

void UWorldCreationSelectTool::SyncParamsFromSelectedActor()
{
	if (!Properties) return;

	if (SelectedWall && IsValid(SelectedWall))
	{
		const FWallParameters& P = SelectedWall->GetWallParameters();
		Properties->WallHeight = FMath::RoundToInt(P.Height);
		Properties->WallThickness = FMath::RoundToInt(P.Thickness);
		Properties->WallMaterial = P.WallMaterial;
		Properties->WallOuterMaterial = P.OuterMaterial;
		Properties->WallInnerMaterial = P.InnerMaterial;
		Properties->WallFrameMaterial = P.FrameMaterial;
		Properties->WallLeafMaterial = P.LeafMaterial;
		Properties->bWallIsCurved = P.bIsCurved;
		Properties->WallCurveArcOffset = FMath::RoundToInt(P.CurveArcOffset);
		Properties->WallArcSegments = P.ArcSegments;
		Properties->WallTopProfile = P.TopProfile;
		Properties->WallEndHeight = FMath::RoundToInt(P.EndHeight);
		Properties->WallPeakOffsetRatio = P.PeakOffsetRatio;
		Properties->WallPeakHeight = FMath::RoundToInt(P.PeakHeight);
		Properties->WallLength = SelectedWall->GetWallArcLength();
	}
	if (SelectedStair && IsValid(SelectedStair))
	{
		const FStairParameters& P = SelectedStair->GetStairParameters();
		Properties->StairShape = P.Shape;
		Properties->StairStyle = P.Style;
		Properties->StairSlabThickness = FMath::RoundToInt(P.SlabThickness);
		Properties->bStairTurnRight = P.bTurnRight;
		Properties->StairLandingDepth = FMath::RoundToInt(P.LandingDepth);
		Properties->StairWellGap = FMath::RoundToInt(P.WellGap);
		Properties->StairOuterRadius = FMath::RoundToInt(P.OuterRadius);
		Properties->StairSweepAngle = FMath::RoundToInt(P.TotalSweepAngle);
		Properties->StairWidth = FMath::RoundToInt(P.Width);
		Properties->StairHeight = FMath::RoundToInt(P.TotalHeight);
		Properties->StepCount = P.StepCount;
		Properties->StairMaterial = P.StairMaterial;
	}
	if (SelectedRamp && IsValid(SelectedRamp))
	{
		const FRampParameters& P = SelectedRamp->GetRampParameters();
		Properties->RampWidth = FMath::RoundToInt(P.Width);
		Properties->RampStartHeight = FMath::RoundToInt(P.StartHeight);
		Properties->RampEndHeight = FMath::RoundToInt(P.EndHeight);
		Properties->RampMaterial = P.RampMaterial;
	}
	if (SelectedFloor && IsValid(SelectedFloor))
	{
		const FFloorParameters& P = SelectedFloor->GetFloorParameters();
		Properties->FloorThickness = FMath::RoundToInt(P.Thickness);
		Properties->FloorHeight = FMath::RoundToInt(P.Height);
		Properties->FloorMaterial = P.FloorMaterial;
	}
	if (SelectedBlock && IsValid(SelectedBlock))
	{
		const FBlockParameters& P = SelectedBlock->GetBlockParameters();
		Properties->BlockShape = P.Shape;
		Properties->BlockWidth = FMath::RoundToInt(P.Width);
		Properties->BlockDepth = FMath::RoundToInt(P.Depth);
		Properties->BlockHeight = FMath::RoundToInt(P.Height);
		Properties->BlockZOffset = FMath::RoundToInt(P.ZOffset);
		Properties->BlockCylinderSides = P.CylinderSides;
		Properties->BlockMaterial = P.BlockMaterial;
	}
	if (SelectedRailing && IsValid(SelectedRailing))
	{
		const FRailingParameters& P = SelectedRailing->GetRailingParameters();
		Properties->RailingHeight = FMath::RoundToInt(P.RailingHeight);
		Properties->RailingPostSpacing = FMath::RoundToInt(P.PostSpacing);
		Properties->RailingHandrailWidth = FMath::RoundToInt(P.HandrailWidth);
		Properties->bRailingMiddleRail = P.bIncludeMiddleRail;
		Properties->bRailingBottomRail = P.bIncludeBottomRail;
		Properties->RailingMaterial = P.RailingMaterial;
	}
	if (SelectedRoof && IsValid(SelectedRoof))
	{
		const FRoofParameters& P = SelectedRoof->GetRoofParameters();
		Properties->RoofType = P.RoofType;
		Properties->RoofBaseZ = FMath::RoundToInt(P.BaseZ);
		Properties->RoofPitchAngle = FMath::RoundToInt(P.PitchAngle);
		Properties->RoofOrientationYaw = FMath::RoundToInt(P.OrientationYaw);
		Properties->RoofOverhang = FMath::RoundToInt(P.Overhang);
		Properties->RoofThickness = FMath::RoundToInt(P.RoofThickness);
		Properties->RoofParapetHeight = FMath::RoundToInt(P.ParapetHeight);
		Properties->RoofMaterial = P.RoofMaterial;
		Properties->RoofFasciaMaterial = P.FasciaMaterial;
	}
}

void UWorldCreationSelectTool::SelectSingleActor(AActor* Actor)
{
	if (!Actor || !IsValid(Actor))
	{
		DeselectAll();
		return;
	}
	SelectedActors.Reset();
	SelectedActors.Add(Actor);
	SelectedFloorVertexIndex = INDEX_NONE;
	UpdateSelectionState();
	if (!Properties->bDoorMode)
	{
		Properties->StatusText = FString::Printf(TEXT("已选中：%s（按住 Shift 点击可多选）"), *Actor->GetActorLabel());
	}
	RefreshAnchors();
}

void UWorldCreationSelectTool::ToggleActorSelection(AActor* Actor)
{
	if (!Actor || !IsValid(Actor)) return;

	if (SelectedActors.Contains(Actor))
	{
		SelectedActors.Remove(Actor);
	}
	else
	{
		SelectedActors.Add(Actor);
	}
	SelectedFloorVertexIndex = INDEX_NONE;
	UpdateSelectionState();
	Properties->StatusText = FString::Printf(TEXT("多选模式：当前已选中 %d 个构件"), SelectedActors.Num());
	RefreshAnchors();
}

void UWorldCreationSelectTool::DeselectAll()
{
	SelectedActors.Reset();
	SelectedFloorVertexIndex = INDEX_NONE;
	UpdateSelectionState();
	if (Properties && !Properties->bDoorMode)
	{
		Properties->StatusText = TEXT("点击选中（Shift 多选 / Delete 删除 / Ctrl+Z 撤回）");
	}
}

bool UWorldCreationSelectTool::TryBeginFloorVertexInteraction(const FVector& HitPos)
{
	if (!SelectedFloor || SelectedActors.Num() != 1 || Properties->bDoorMode)
	{
		return false;
	}

	const TArray<FVector>& Verts = SelectedFloor->GetVertices();
	if (Verts.Num() < 3) return false;

	const float TopZ = SelectedFloor->GetFloorParameters().Height;
	const float Threshold = FMath::Max(25.0f, static_cast<float>(Properties->CloseThreshold) * 0.7f);

	// 1. 优先命中已有楼板顶点 -> 进入顶点拖拽
	for (int32 i = 0; i < Verts.Num(); ++i)
	{
		const FVector VTop(Verts[i].X, Verts[i].Y, TopZ);
		if (FVector::Dist(HitPos, VTop) < Threshold)
		{
			SelectedFloorVertexIndex = i;
			bIsDraggingFloorVertex = true;
			DraggedFloorVertexOrigPos = Verts[i];
			if (GEditor)
			{
				ActiveFloorVertexTransactionIndex = GEditor->BeginTransaction(LOCTEXT("MoveFloorVertex", "拖动楼板顶点"));
				SelectedFloor->Modify();
			}
			BeginCollisionDefer(SelectedFloor);
			Properties->StatusText = FString::Printf(TEXT("正在拖动楼板顶点 #%d（按 Backspace 可删除该顶点）"), i);
			return true;
		}
	}

	// 2. 命中边中点（绿色 + 号）-> 在该边插入新顶点并立即支持拖拽
	for (int32 i = 0; i < Verts.Num(); ++i)
	{
		const FVector& A = Verts[i];
		const FVector& B = Verts[(i + 1) % Verts.Num()];
		const FVector Mid((A.X + B.X) * 0.5f, (A.Y + B.Y) * 0.5f, TopZ);
		if (FVector::Dist(HitPos, Mid) < Threshold)
		{
			if (GEditor)
			{
				ActiveFloorVertexTransactionIndex = GEditor->BeginTransaction(LOCTEXT("InsertFloorVertex", "插入楼板顶点"));
			}
			SelectedFloor->Modify();
			BeginCollisionDefer(SelectedFloor);
			TArray<FVector> NewVerts = Verts;
			const int32 InsertIdx = i + 1;
			NewVerts.Insert(Mid, InsertIdx);
			SelectedFloor->SetVertices(NewVerts);

			SelectedFloorVertexIndex = InsertIdx;
			bIsDraggingFloorVertex = true;
			DraggedFloorVertexOrigPos = Mid;
			Properties->StatusText = FString::Printf(TEXT("已在边 #%d 插入新顶点并可拖动调整"), i);
			RefreshAnchors();
			return true;
		}
	}

	return false;
}

FInputRayHit UWorldCreationSelectTool::CanBeginClickDragSequence(const FInputDeviceRay& PressPos)
{
	FVector Temp;
	return FindRayHit(PressPos.WorldRay, Temp);
}

void UWorldCreationSelectTool::OnClickPress(const FInputDeviceRay& PressPos)
{
	FVector HitPos;
	FInputRayHit HitResult = FindRayHit(PressPos.WorldRay, HitPos);
	if (!HitResult.bHit) return;

	const bool bShiftDown = FSlateApplication::IsInitialized() && FSlateApplication::Get().GetModifierKeys().IsShiftDown();

	// 0. 选中单个楼板时的顶点拖拽 / 边中点插入
	if (!bShiftDown && TryBeginFloorVertexInteraction(HitPos))
	{
		return;
	}

	// 1. 共享锚点拖拽
	if (!bShiftDown && Properties->bShowAnchors)
	{
		RefreshAnchors();
		FVector AP;
		if (FindAnchorNear(HitPos, static_cast<float>(Properties->CloseThreshold), AP))
		{
				bIsDraggingAnchor = true;
				DraggedAnchorOriginalPos = AP;
				DraggedAnchorCurrentPos = AP;
				HighlightedAnchor = AP;
				bHasHighlightedAnchor = true;
				Properties->StatusText = TEXT("拖动共享锚点以联动调整");

				DraggedAffectedActors.Empty();
				if (GEditor)
				{
					ActiveAnchorTransactionIndex = GEditor->BeginTransaction(LOCTEXT("MoveAnchorTransaction", "移动共享锚点"));
				}

				for (AActor* Actor : TargetWorld->PersistentLevel->Actors)
				{
					if (!Actor || !IsValid(Actor) || Actor->HasAnyFlags(RF_Transient) || Actor->IsTemporarilyHiddenInEditor()) continue;

					if (AWorldCreationWallActor* Wall = Cast<AWorldCreationWallActor>(Actor))
					{
						const FWallParameters& Params = Wall->GetWallParameters();
						if (Params.StartPoint.Equals(AP) || Params.EndPoint.Equals(AP))
						{
							Wall->Modify();
							DraggedAffectedActors.Add(Wall);
						}
					}
					else if (AWorldCreationStairActor* Stair = Cast<AWorldCreationStairActor>(Actor))
					{
						const FStairParameters& Params = Stair->GetStairParameters();
						if (Params.StartPoint.Equals(AP) || Params.EndPoint.Equals(AP))
						{
							Stair->Modify();
							DraggedAffectedActors.Add(Stair);
						}
					}
					else if (AWorldCreationRampActor* Ramp = Cast<AWorldCreationRampActor>(Actor))
					{
						const FRampParameters& Params = Ramp->GetRampParameters();
						if (Params.StartPoint.Equals(AP) || Params.EndPoint.Equals(AP))
						{
							Ramp->Modify();
							DraggedAffectedActors.Add(Ramp);
						}
					}
					else if (AWorldCreationFloorActor* Floor = Cast<AWorldCreationFloorActor>(Actor))
					{
						for (const FVector& V : Floor->GetVertices())
						{
							if (V.Equals(AP))
							{
								Floor->Modify();
								DraggedAffectedActors.Add(Floor);
								break;
							}
						}
					}
					else if (AWorldCreationRailingActor* Railing = Cast<AWorldCreationRailingActor>(Actor))
					{
						const FRailingParameters& Params = Railing->GetRailingParameters();
						if (Params.StartPoint.Equals(AP) || Params.EndPoint.Equals(AP))
						{
							Railing->Modify();
							DraggedAffectedActors.Add(Railing);
						}
					}
				}
				for (const TWeakObjectPtr<AActor>& ActorPtr : DraggedAffectedActors)
				{
					BeginCollisionDefer(ActorPtr.Get());
				}
				return;
		}
	}

	// 2. 门洞模式
	if (Properties->bDoorMode)
	{
		AWorldCreationWallActor* HitWall = nullptr;
		FInputRayHit WallHit = FindWallHit(PressPos.WorldRay, HitWall);
		if (WallHit.bHit && HitWall)
		{
			const float WallArcLen = HitWall->GetWallArcLength();
			const float HitPosAlongWall = ComputePosAlongWall(HitWall, HitPos);

			const TArray<FWallOpening>& Openings = HitWall->GetOpenings();
			for (int32 i = 0; i < Openings.Num(); i++)
			{
				const FWallOpening& Op = Openings[i];
				if (FMath::Abs(HitPosAlongWall - Op.Position) < Op.Width * 0.5f + 10.0f)
				{
					Properties->SelectedOpeningIndex = i;
					Properties->OpeningWidth = FMath::RoundToInt(Op.Width);
					Properties->OpeningHeight = FMath::RoundToInt(Op.Height);
					Properties->OpeningZOffset = FMath::RoundToInt(Op.ZOffset);
					Properties->OpeningShape = Op.Shape;
					Properties->OpeningArchSegments = Op.ArchSegments;
					Properties->bOpeningGenerateFrame = Op.bGenerateFrame;
					Properties->OpeningFrameThickness = FMath::RoundToInt(Op.FrameThickness);
					Properties->OpeningFrameDepthOffset = FMath::RoundToInt(Op.FrameDepthOffset);
					Properties->OpeningFillType = Op.FillType;
					Properties->OpeningDoorOpenAngle = FMath::RoundToInt(Op.DoorOpenAngle);
					Properties->bOpeningFlipDoorSwing = Op.bFlipDoorSwing;
					Properties->bOpeningFillHasCollision = Op.bFillHasCollision;
					Properties->StatusText = FString::Printf(TEXT("已选中门洞 #%d（%s）"), i, *HitWall->GetActorLabel());
					SelectSingleActor(HitWall);

					bIsDraggingOpening = true;
					if (GEditor)
					{
						ActiveOpeningTransactionIndex = GEditor->BeginTransaction(LOCTEXT("MoveOpeningTransaction", "移动墙体门洞"));
						HitWall->Modify();
					}
					BeginCollisionDefer(HitWall);
					return;
				}
			}

			SelectSingleActor(HitWall);

			FScopedTransaction Transaction(LOCTEXT("AddOpeningTransaction", "创建墙体门洞"));
			HitWall->Modify();

			const float HalfOpW = static_cast<float>(Properties->OpeningWidth) * 0.5f;
			const float StartDist = FMath::Clamp(HitPosAlongWall, HalfOpW, FMath::Max(HalfOpW, WallArcLen - HalfOpW));
			FWallOpening NewOpening;
			NewOpening.Position = StartDist;
			NewOpening.Width = static_cast<float>(Properties->OpeningWidth);
			NewOpening.Height = static_cast<float>(Properties->OpeningHeight);
			NewOpening.ZOffset = static_cast<float>(Properties->OpeningZOffset);
			NewOpening.Shape = Properties->OpeningShape;
			NewOpening.ArchSegments = Properties->OpeningArchSegments;
			NewOpening.bGenerateFrame = Properties->bOpeningGenerateFrame;
			NewOpening.FrameThickness = static_cast<float>(Properties->OpeningFrameThickness);
			NewOpening.FrameDepthOffset = static_cast<float>(Properties->OpeningFrameDepthOffset);
			NewOpening.FillType = Properties->OpeningFillType;
			NewOpening.DoorOpenAngle = static_cast<float>(Properties->OpeningDoorOpenAngle);
			NewOpening.bFlipDoorSwing = Properties->bOpeningFlipDoorSwing;
			NewOpening.bFillHasCollision = Properties->bOpeningFillHasCollision;
			HitWall->AddOpening(NewOpening);
			Properties->SelectedOpeningIndex = HitWall->GetOpenings().Num() - 1;
			Properties->StatusText = FString::Printf(TEXT("已在 %.0f cm 处创建门洞"), StartDist);
			return;
		}
	}

	// 3. 命中建筑构件（墙体 / 楼梯 / 坡道 / 楼板）
	AActor* HitBuildActor = nullptr;
	AWorldCreationWallActor* HitWall2 = nullptr;
	if (FindWallHit(PressPos.WorldRay, HitWall2).bHit && HitWall2)
	{
		HitBuildActor = HitWall2;
	}
	else
	{
		FCollisionObjectQueryParams QueryParams2(FCollisionObjectQueryParams::AllObjects);
		FHitResult AnyHit;
		if (TargetWorld->LineTraceSingleByObjectType(AnyHit, PressPos.WorldRay.Origin, PressPos.WorldRay.PointAt(999999), QueryParams2))
		{
			AActor* Candidate = AnyHit.GetActor();
			if (Candidate && !Candidate->IsTemporarilyHiddenInEditor() && FWorldCreationMeshBaker::GetBuildActorProceduralMesh(Candidate) != nullptr)
			{
				HitBuildActor = Candidate;
			}
		}
	}

	if (HitBuildActor)
	{
		if (bShiftDown)
		{
			ToggleActorSelection(HitBuildActor);
		}
		else
		{
			SelectSingleActor(HitBuildActor);
		}
		return;
	}

	// 4. 点击空白处：启动视口 2D 框选（若仅轻点未拖动则在 Release 时取消选中）
	if (PressPos.bHas2D)
	{
		bIsBoxSelecting = true;
		BoxStartScreenPos = PressPos.ScreenPosition;
		BoxCurrentScreenPos = PressPos.ScreenPosition;
		bBoxAddMode = bShiftDown;
		bBoxSubtractMode = FSlateApplication::IsInitialized() && FSlateApplication::Get().GetModifierKeys().IsAltDown();
		return;
	}

	if (!bShiftDown)
	{
		DeselectAll();
	}
}

void UWorldCreationSelectTool::OnClickDrag(const FInputDeviceRay& DragPos)
{
	// 0. 视口框选拖拽
	if (bIsBoxSelecting)
	{
		if (DragPos.bHas2D)
		{
			BoxCurrentScreenPos = DragPos.ScreenPosition;
		}
		return;
	}
	// 1. 拖动单个楼板顶点
	if (bIsDraggingFloorVertex && SelectedFloor && IsValid(SelectedFloor))
	{
		const float FloorZ = SelectedFloor->GetFloorParameters().Height;
		FVector NewPos = DraggedFloorVertexOrigPos;
		if (FMath::Abs(DragPos.WorldRay.Direction.Z) > 0.001f)
		{
			const float T = (FloorZ - DragPos.WorldRay.Origin.Z) / DragPos.WorldRay.Direction.Z;
			if (T > 0.0f)
			{
				NewPos = DragPos.WorldRay.Origin + DragPos.WorldRay.Direction * T;
				NewPos.Z = FloorZ;
			}
		}

		if (Properties->bEnableLengthSnap)
		{
			const float SnapUnit = static_cast<float>(Properties->SnapLength);
			NewPos.X = FMath::RoundToFloat(NewPos.X / SnapUnit) * SnapUnit;
			NewPos.Y = FMath::RoundToFloat(NewPos.Y / SnapUnit) * SnapUnit;
		}

		if (SelectedFloor->GetVertices().IsValidIndex(SelectedFloorVertexIndex))
		{
			SelectedFloor->UpdateVertex(SelectedFloorVertexIndex, NewPos);
		}
		return;
	}

	// 2. 拖动门洞
	if (Properties->bDoorMode && bIsDraggingOpening && SelectedWall && Properties->SelectedOpeningIndex >= 0 && !bIsDraggingAnchor)
	{
		FVector HitPos;
		FInputRayHit HitResult = FindRayHit(DragPos.WorldRay, HitPos);
		if (!HitResult.bHit) return;

		const float WallArcLen = SelectedWall->GetWallArcLength();
		float PosAlongWall = ComputePosAlongWall(SelectedWall, HitPos);

		const TArray<FWallOpening>& OpeningList = SelectedWall->GetOpenings();
		if (!OpeningList.IsValidIndex(Properties->SelectedOpeningIndex)) return;
		const FWallOpening& Current = OpeningList[Properties->SelectedOpeningIndex];
		const float MinPos = Current.Width * 0.5f;
		const float MaxPos = FMath::Max(MinPos, WallArcLen - Current.Width * 0.5f);
		PosAlongWall = FMath::Clamp(PosAlongWall, MinPos, MaxPos);

		if (Properties->bEnableLengthSnap)
		{
			const float SnapUnit = static_cast<float>(Properties->SnapLength);
			PosAlongWall = FMath::RoundToFloat(PosAlongWall / SnapUnit) * SnapUnit;
			PosAlongWall = FMath::Clamp(PosAlongWall, MinPos, MaxPos);
		}

		FWallOpening Updated = Current;
		Updated.Position = PosAlongWall;
		SelectedWall->Modify();
		SelectedWall->UpdateOpening(Properties->SelectedOpeningIndex, Updated);
		Properties->StatusText = FString::Printf(TEXT("正在移动门洞至 %.0f cm"), PosAlongWall);
		return;
	}

	// 3. 拖动共享锚点
	if (bIsDraggingAnchor)
	{
		FVector HitPos;
		FInputRayHit HitResult = FindRayHit(DragPos.WorldRay, HitPos);
		if (!HitResult.bHit) return;

		HitPos.Z = DraggedAnchorOriginalPos.Z;

		if (Properties->bEnableLengthSnap)
		{
			const float SnapUnit = static_cast<float>(Properties->SnapLength);
			FVector Delta = HitPos - DraggedAnchorCurrentPos;
			Delta.X = FMath::RoundToFloat(Delta.X / SnapUnit) * SnapUnit;
			Delta.Y = FMath::RoundToFloat(Delta.Y / SnapUnit) * SnapUnit;
			HitPos = DraggedAnchorCurrentPos + Delta;
		}

		for (const TWeakObjectPtr<AActor>& ActorPtr : DraggedAffectedActors)
		{
			AActor* Actor = ActorPtr.Get();
			if (!Actor || !IsValid(Actor)) continue;

			if (AWorldCreationWallActor* Wall = Cast<AWorldCreationWallActor>(Actor))
			{
				FWallParameters P = Wall->GetWallParameters();
				bool bChanged = false;
				if (P.StartPoint.Equals(DraggedAnchorCurrentPos)) { P.StartPoint = HitPos; bChanged = true; }
				if (P.EndPoint.Equals(DraggedAnchorCurrentPos)) { P.EndPoint = HitPos; bChanged = true; }
				if (bChanged)
				{
					Wall->Modify();
					Wall->SetWallParameters(P);
					if (Wall == SelectedWall) Properties->WallLength = FVector::Dist2D(P.StartPoint, P.EndPoint);
				}
			}
			else if (AWorldCreationStairActor* Stair = Cast<AWorldCreationStairActor>(Actor))
			{
				FStairParameters P = Stair->GetStairParameters();
				bool bChanged = false;
				if (P.StartPoint.Equals(DraggedAnchorCurrentPos)) { P.StartPoint = HitPos; bChanged = true; }
				if (P.EndPoint.Equals(DraggedAnchorCurrentPos)) { P.EndPoint = HitPos; bChanged = true; }
				if (bChanged)
				{
					Stair->Modify();
					Stair->SetStairParameters(P);
				}
			}
			else if (AWorldCreationRampActor* Ramp = Cast<AWorldCreationRampActor>(Actor))
			{
				FRampParameters P = Ramp->GetRampParameters();
				bool bChanged = false;
				if (P.StartPoint.Equals(DraggedAnchorCurrentPos)) { P.StartPoint = HitPos; bChanged = true; }
				if (P.EndPoint.Equals(DraggedAnchorCurrentPos)) { P.EndPoint = HitPos; bChanged = true; }
				if (bChanged)
				{
					Ramp->Modify();
					Ramp->SetRampParameters(P);
				}
			}
			else if (AWorldCreationFloorActor* Floor = Cast<AWorldCreationFloorActor>(Actor))
			{
				TArray<FVector> FloorVerts = Floor->GetVertices();
				bool bChanged = false;
				for (int32 i = 0; i < FloorVerts.Num(); i++)
				{
					if (FloorVerts[i].Equals(DraggedAnchorCurrentPos))
					{
						FloorVerts[i] = HitPos;
						bChanged = true;
					}
				}
				if (bChanged)
				{
					Floor->Modify();
					Floor->SetVertices(FloorVerts);
				}
			}
			else if (AWorldCreationRailingActor* Railing = Cast<AWorldCreationRailingActor>(Actor))
			{
				FRailingParameters P = Railing->GetRailingParameters();
				bool bChanged = false;
				if (P.StartPoint.Equals(DraggedAnchorCurrentPos)) { P.StartPoint = HitPos; bChanged = true; }
				if (P.EndPoint.Equals(DraggedAnchorCurrentPos)) { P.EndPoint = HitPos; bChanged = true; }
				if (bChanged)
				{
					Railing->Modify();
					Railing->SetRailingParameters(P);
				}
			}
		}

		DraggedAnchorCurrentPos = HitPos;
		if (SelectedActor && TransformProxy)
		{
			TransformProxy->SetTransform(SelectedActor->GetActorTransform());
		}
		HighlightedAnchor = HitPos;
		bHasHighlightedAnchor = true;
		Properties->StatusText = TEXT("正在拖动锚点...");
	}
}

void UWorldCreationSelectTool::OnClickRelease(const FInputDeviceRay& ReleasePos)
{
	if (bIsBoxSelecting)
	{
		if (ReleasePos.bHas2D)
		{
			BoxCurrentScreenPos = ReleasePos.ScreenPosition;
		}
		bIsBoxSelecting = false;
		if (FVector2D::Distance(BoxStartScreenPos, BoxCurrentScreenPos) < 6.0f)
		{
			if (!bBoxAddMode && !bBoxSubtractMode)
			{
				DeselectAll();
			}
		}
		else
		{
			CommitBoxSelection();
		}
		return;
	}
	if (bIsDraggingFloorVertex)
	{
		bIsDraggingFloorVertex = false;
		if (GEditor && ActiveFloorVertexTransactionIndex != INDEX_NONE)
		{
			GEditor->EndTransaction();
			ActiveFloorVertexTransactionIndex = INDEX_NONE;
		}
		FlushDeferredCollision(true);
		RefreshAnchors();
		return;
	}

	if (bIsDraggingOpening)
	{
		bIsDraggingOpening = false;
		if (GEditor && ActiveOpeningTransactionIndex != INDEX_NONE)
		{
			GEditor->EndTransaction();
			ActiveOpeningTransactionIndex = INDEX_NONE;
		}
		FlushDeferredCollision(true);
	}

	if (bIsDraggingAnchor)
	{
		bIsDraggingAnchor = false;
		bHasHighlightedAnchor = false;

		const bool bMoved = !DraggedAnchorOriginalPos.Equals(DraggedAnchorCurrentPos, 0.01f);
		TArray<AWorldCreationWallActor*> AffectedWalls;
		TArray<AActor*> AffectedOthers;
		for (const TWeakObjectPtr<AActor>& ActorPtr : DraggedAffectedActors)
		{
			AActor* Actor = ActorPtr.Get();
			if (!Actor || !IsValid(Actor)) continue;
			if (AWorldCreationWallActor* WallActor = Cast<AWorldCreationWallActor>(Actor))
			{
				AffectedWalls.Add(WallActor);
			}
			else
			{
				AffectedOthers.Add(Actor);
			}
		}

		// 结束碰撞延后状态，释放时统一完整重建受影响构件并刷新墙体斜切
		FlushDeferredCollision(false);
		if (AffectedWalls.Num() > 0)
		{
			if (TargetWorld)
			{
				AWorldCreationWallActor::UpdateWallsAndNeighborsBatch(AffectedWalls, TargetWorld);
			}
			else
			{
				for (AWorldCreationWallActor* WallActor : AffectedWalls)
				{
					WallActor->RebuildMesh();
				}
			}
		}
		for (AActor* Actor : AffectedOthers)
		{
			UWorldCreationEditorMode::RebuildBuildActorMesh(Actor);
		}
		if (bMoved)
		{
			Properties->StatusText = TEXT("锚点已移动（可按 Ctrl+Z 撤回）");
		}

		if (GEditor && ActiveAnchorTransactionIndex != INDEX_NONE)
		{
			if (bMoved) GEditor->EndTransaction();
			else GEditor->CancelTransaction(ActiveAnchorTransactionIndex);
			ActiveAnchorTransactionIndex = INDEX_NONE;
		}
		DraggedAffectedActors.Empty();
		RefreshAnchors();
	}
}

void UWorldCreationSelectTool::OnTerminateDragSequence()
{
	EndActiveDragTransactions(true);
}

// ===== 公共动作接口（供 Slate 面板与快捷键调用） =====

bool UWorldCreationSelectTool::DeleteSelected()
{
	if (!TargetWorld) return false;

	// 若处于门洞模式且选中了某个门洞，优先删除门洞
	if (Properties && Properties->bDoorMode && HasSelectedOpening())
	{
		return DeleteSelectedOpening();
	}

	if (SelectedActors.Num() == 0)
	{
		return false;
	}

	FScopedTransaction Transaction(LOCTEXT("DeleteBuildActorsTransaction", "删除选中建筑构件"));

	TArray<AActor*> ActorsToDelete;
	TArray<FWallParameters> RemovedWallParams;
	for (const TObjectPtr<AActor>& Ptr : SelectedActors)
	{
		if (AActor* Act = Ptr.Get(); Act && IsValid(Act))
		{
			ActorsToDelete.Add(Act);
			if (AWorldCreationWallActor* W = Cast<AWorldCreationWallActor>(Act))
			{
				RemovedWallParams.Add(W->GetWallParameters());
			}
		}
	}

	const int32 DeletedCount = ActorsToDelete.Num();
	DeselectAll();

	for (AActor* Act : ActorsToDelete)
	{
		Act->Modify();
		TargetWorld->EditorDestroyActor(Act, true);
	}

	for (const FWallParameters& Params : RemovedWallParams)
	{
		AWorldCreationWallActor::UpdateNeighborsForRemovedWall(Params, TargetWorld);
	}

	if (Properties)
	{
		Properties->StatusText = FString::Printf(TEXT("已删除 %d 个构件（可按 Ctrl+Z 撤回）"), DeletedCount);
	}
	RefreshAnchors();
	return DeletedCount > 0;
}

void UWorldCreationSelectTool::ClearSelection()
{
	DeselectAll();
}

void UWorldCreationSelectTool::SelectAllOnActiveFloor()
{
	if (!TargetWorld) return;

	const int32 TargetFloor = ParentMode ? ParentMode->ActiveFloorLevel : 0;
	SelectedActors.Reset();

	for (TActorIterator<AActor> It(TargetWorld); It; ++It)
	{
		AActor* Act = *It;
		if (!Act || !IsValid(Act) || Act->HasAnyFlags(RF_Transient) || Act->IsTemporarilyHiddenInEditor())
		{
			continue;
		}
		bool bIsBuild = false;
		const int32 FloorLvl = UWorldCreationEditorMode::GetActorFloorLevel(Act, bIsBuild);
		if (bIsBuild && FloorLvl == TargetFloor)
		{
			SelectedActors.Add(Act);
		}
	}

	UpdateSelectionState();
	if (Properties)
	{
		Properties->StatusText = FString::Printf(TEXT("已全选当前楼层共 %d 个构件"), SelectedActors.Num());
	}
}

void UWorldCreationSelectTool::SelectByTypeOnActiveFloor(EBuildActorType TargetType)
{
	if (!TargetWorld) return;

	const int32 TargetFloor = ParentMode ? ParentMode->ActiveFloorLevel : 0;
	SelectedActors.Reset();

	for (TActorIterator<AActor> It(TargetWorld); It; ++It)
	{
		AActor* Act = *It;
		if (!Act || !IsValid(Act) || Act->HasAnyFlags(RF_Transient) || Act->IsTemporarilyHiddenInEditor())
		{
			continue;
		}
		bool bIsBuild = false;
		const int32 FloorLvl = UWorldCreationEditorMode::GetActorFloorLevel(Act, bIsBuild);
		if (!bIsBuild || FloorLvl != TargetFloor)
		{
			continue;
		}

		bool bMatch = false;
		switch (TargetType)
		{
		case EBuildActorType::Wall:    bMatch = Act->IsA<AWorldCreationWallActor>(); break;
		case EBuildActorType::Floor:   bMatch = Act->IsA<AWorldCreationFloorActor>(); break;
		case EBuildActorType::Stair:   bMatch = Act->IsA<AWorldCreationStairActor>(); break;
		case EBuildActorType::Ramp:    bMatch = Act->IsA<AWorldCreationRampActor>(); break;
		case EBuildActorType::Block:   bMatch = Act->IsA<AWorldCreationBlockActor>(); break;
		case EBuildActorType::Railing: bMatch = Act->IsA<AWorldCreationRailingActor>(); break;
		case EBuildActorType::Roof:    bMatch = Act->IsA<AWorldCreationRoofActor>(); break;
		default: break;
		}

		if (bMatch)
		{
			SelectedActors.Add(Act);
		}
	}

	UpdateSelectionState();
	if (Properties)
	{
		Properties->StatusText = FString::Printf(TEXT("已按类型选中当前楼层 %d 个构件"), SelectedActors.Num());
	}
}

bool UWorldCreationSelectTool::DuplicateSelected(const FVector& Offset)
{
	if (!TargetWorld || SelectedActors.Num() == 0) return false;

	FScopedTransaction Transaction(LOCTEXT("DuplicateSelectedBuildActorsTx", "复制选中建筑构件"));
	TArray<AActor*> NewSelection;
	TArray<AWorldCreationWallActor*> ClonedWalls;

	for (const TObjectPtr<AActor>& Ptr : SelectedActors)
	{
		AActor* Src = Ptr.Get();
		if (!Src || !IsValid(Src)) continue;

		bool bIsBuild = false;
		const int32 OrigFloor = UWorldCreationEditorMode::GetActorFloorLevel(Src, bIsBuild);
		if (!bIsBuild) continue;

		if (AActor* Cloned = UWorldCreationEditorMode::CloneBuildActor(TargetWorld, Src, Offset, OrigFloor, ParentMode))
		{
			NewSelection.Add(Cloned);
			if (AWorldCreationWallActor* W = Cast<AWorldCreationWallActor>(Cloned))
			{
				ClonedWalls.Add(W);
			}
		}
	}

	if (ClonedWalls.Num() > 0)
	{
		AWorldCreationWallActor::UpdateWallsAndNeighborsBatch(ClonedWalls, TargetWorld);
	}

	if (NewSelection.Num() > 0)
	{
		SelectedActors.Reset();
		for (AActor* A : NewSelection)
		{
			SelectedActors.Add(A);
		}
		UpdateSelectionState();
		RefreshAnchors();
		if (Properties)
		{
			Properties->StatusText = FString::Printf(TEXT("已复制 %d 个构件（可 Ctrl+Z 撤回）"), NewSelection.Num());
		}
		return true;
	}
	return false;
}

int32 UWorldCreationSelectTool::ArrayDuplicateSelected()
{
	if (!TargetWorld || !Properties || SelectedActors.Num() == 0) return 0;

	const int32 Count = FMath::Clamp(Properties->ArrayCopyCount, 1, 50);
	const FVector StepOffset(
		static_cast<float>(Properties->ArrayOffsetX),
		static_cast<float>(Properties->ArrayOffsetY),
		static_cast<float>(Properties->ArrayOffsetZ));

	if (StepOffset.IsNearlyZero(0.1f))
	{
		Properties->StatusText = TEXT("请先设置非零阵列步进偏移 X/Y/Z");
		return 0;
	}

	FScopedTransaction Transaction(LOCTEXT("ArrayDuplicateBuildActorsTx", "线性阵列复制建筑构件"));
	TArray<AActor*> Sources;
	for (const TObjectPtr<AActor>& Ptr : SelectedActors)
	{
		if (AActor* Src = Ptr.Get(); Src && IsValid(Src))
		{
			Sources.Add(Src);
		}
	}

	TArray<AActor*> AllCreated;
	TArray<AWorldCreationWallActor*> ClonedWalls;
	for (int32 Step = 1; Step <= Count; ++Step)
	{
		const FVector CurOffset = StepOffset * static_cast<float>(Step);
		for (AActor* Src : Sources)
		{
			bool bIsBuild = false;
			const int32 OrigFloor = UWorldCreationEditorMode::GetActorFloorLevel(Src, bIsBuild);
			if (!bIsBuild) continue;

			if (AActor* Cloned = UWorldCreationEditorMode::CloneBuildActor(TargetWorld, Src, CurOffset, OrigFloor, ParentMode))
			{
				AllCreated.Add(Cloned);
				if (AWorldCreationWallActor* W = Cast<AWorldCreationWallActor>(Cloned))
				{
					ClonedWalls.Add(W);
				}
			}
		}
	}

	if (ClonedWalls.Num() > 0)
	{
		AWorldCreationWallActor::UpdateWallsAndNeighborsBatch(ClonedWalls, TargetWorld);
	}

	if (AllCreated.Num() > 0)
	{
		SelectedActors.Reset();
		for (AActor* A : AllCreated)
		{
			SelectedActors.Add(A);
		}
		UpdateSelectionState();
		RefreshAnchors();
		Properties->StatusText = FString::Printf(TEXT("已阵列生成 %d 份共 %d 个构件"), Count, AllCreated.Num());
	}
	return AllCreated.Num();
}

bool UWorldCreationSelectTool::FlipSelectedWallsFacing()
{
	if (!TargetWorld) return false;

	TArray<AWorldCreationWallActor*> Walls;
	for (const TObjectPtr<AActor>& Ptr : SelectedActors)
	{
		if (AWorldCreationWallActor* W = Cast<AWorldCreationWallActor>(Ptr.Get()))
		{
			Walls.Add(W);
		}
	}
	if (Walls.Num() == 0) return false;

	FScopedTransaction Transaction(LOCTEXT("FlipWallsFacingTx", "翻转墙体内外朝向"));
	for (AWorldCreationWallActor* W : Walls)
	{
		W->Modify();
		W->FlipWallFacing();
	}
	SyncParamsFromSelectedActor();
	if (Properties)
	{
		Properties->StatusText = FString::Printf(TEXT("已翻转 %d 面墙的内外朝向 (+Y/-Y 互换)"), Walls.Num());
	}
	return true;
}

float UWorldCreationSelectTool::ComputePosAlongWall(const AWorldCreationWallActor* Wall, const FVector& WorldPos) const
{
	if (!Wall) return 0.0f;

	if (!Wall->IsCurvedWall())
	{
		const FVector WallDir = Wall->GetWallDirection();
		const float HalfLen = Wall->GetWallLength() * 0.5f;
		const FVector LocalHit = WorldPos - Wall->GetActorLocation();
		return FVector::DotProduct(LocalHit, WallDir) + HalfLen;
	}

	const float TotalArc = Wall->GetWallArcLength();
	const FTransform WallXform = Wall->GetActorTransform();
	constexpr int32 Samples = 48;
	float BestDistSq = FLT_MAX;
	float BestArc = TotalArc * 0.5f;
	for (int32 i = 0; i <= Samples; ++i)
	{
		const float S = TotalArc * (static_cast<float>(i) / static_cast<float>(Samples));
		const FVector WorldPt = WallXform.TransformPosition(Wall->EvaluateLocalCenterline(S));
		const float DSq = FVector::DistSquared2D(WorldPos, WorldPt);
		if (DSq < BestDistSq)
		{
			BestDistSq = DSq;
			BestArc = S;
		}
	}
	return BestArc;
}

void UWorldCreationSelectTool::CommitBoxSelection()
{
	if (!TargetWorld || !GCurrentLevelEditingViewportClient || !GCurrentLevelEditingViewportClient->Viewport)
	{
		return;
	}

	FEditorViewportClient* ViewportClient = GCurrentLevelEditingViewportClient;
	FSceneViewFamilyContext ViewFamily(FSceneViewFamily::ConstructionValues(
		ViewportClient->Viewport,
		ViewportClient->GetScene(),
		ViewportClient->EngineShowFlags));
	FSceneView* SceneView = ViewportClient->CalcSceneView(&ViewFamily);
	if (!SceneView) return;

	const float MinX = FMath::Min(BoxStartScreenPos.X, BoxCurrentScreenPos.X);
	const float MaxX = FMath::Max(BoxStartScreenPos.X, BoxCurrentScreenPos.X);
	const float MinY = FMath::Min(BoxStartScreenPos.Y, BoxCurrentScreenPos.Y);
	const float MaxY = FMath::Max(BoxStartScreenPos.Y, BoxCurrentScreenPos.Y);

	if (!bBoxAddMode && !bBoxSubtractMode)
	{
		SelectedActors.Reset();
	}

	int32 HitCount = 0;
	for (TActorIterator<AActor> It(TargetWorld); It; ++It)
	{
		AActor* Act = *It;
		if (!Act || !IsValid(Act) || Act->HasAnyFlags(RF_Transient) || Act->IsTemporarilyHiddenInEditor())
		{
			continue;
		}
		if (FWorldCreationMeshBaker::GetBuildActorProceduralMesh(Act) == nullptr)
		{
			continue;
		}

		FVector TestPt = Act->GetActorLocation();
		if (const AWorldCreationFloorActor* F = Cast<AWorldCreationFloorActor>(Act))
		{
			TestPt = F->GetFloorCenter();
		}

		FVector2D ScreenPos;
		if (SceneView->WorldToPixel(TestPt, ScreenPos))
		{
			if (ScreenPos.X >= MinX && ScreenPos.X <= MaxX && ScreenPos.Y >= MinY && ScreenPos.Y <= MaxY)
			{
				++HitCount;
				if (bBoxSubtractMode)
				{
					SelectedActors.Remove(Act);
				}
				else
				{
					SelectedActors.AddUnique(Act);
				}
			}
		}
	}

	UpdateSelectionState();
	if (Properties)
	{
		Properties->StatusText = FString::Printf(TEXT("框选完成：当前共选中 %d 个构件"), SelectedActors.Num());
	}
}

void UWorldCreationSelectTool::HandleBackspaceAction()
{
	if (Properties && Properties->bDoorMode && HasSelectedOpening())
	{
		DeleteSelectedOpening();
		return;
	}

	// 删除选中的楼板顶点（至少保留 3 个顶点）
	if (SelectedFloor && SelectedActors.Num() == 1 && SelectedFloor->GetVertices().IsValidIndex(SelectedFloorVertexIndex))
	{
		TArray<FVector> Verts = SelectedFloor->GetVertices();
		if (Verts.Num() <= 3)
		{
			if (Properties) Properties->StatusText = TEXT("楼板至少需要保留 3 个顶点");
			return;
		}

		FScopedTransaction Transaction(LOCTEXT("DeleteFloorVertex", "删除楼板顶点"));
		SelectedFloor->Modify();
		Verts.RemoveAt(SelectedFloorVertexIndex);
		SelectedFloor->SetVertices(Verts);
		SelectedFloorVertexIndex = INDEX_NONE;
		RefreshAnchors();
		if (Properties) Properties->StatusText = TEXT("已删除选中的楼板顶点");
		return;
	}

	DeleteSelected();
}

void UWorldCreationSelectTool::ApplyOpeningPreset(
	int32 Width,
	int32 Height,
	int32 ZOffset,
	EWallOpeningShape Shape,
	bool bGenerateFrame,
	EWallOpeningFillType FillType)
{
	if (!Properties) return;

	Properties->bDoorMode = true;
	Properties->OpeningWidth = Width;
	Properties->OpeningHeight = Height;
	Properties->OpeningZOffset = ZOffset;
	Properties->OpeningShape = Shape;
	Properties->bOpeningGenerateFrame = bGenerateFrame;
	Properties->OpeningFillType = FillType;

	if (ParentMode)
	{
		ParentMode->SavedSelectDoorMode = true;
		ParentMode->SavedSelectOpeningWidth = Width;
		ParentMode->SavedSelectOpeningHeight = Height;
		ParentMode->SavedSelectOpeningZOffset = ZOffset;
		ParentMode->SavedSelectOpeningShape = Shape;
		ParentMode->SavedSelectOpeningGenerateFrame = bGenerateFrame;
		ParentMode->SavedSelectOpeningFillType = FillType;
		ParentMode->SaveSettingsToConfig();
	}

	if (SelectedWall && SelectedWall->GetOpenings().IsValidIndex(Properties->SelectedOpeningIndex))
	{
		FScopedTransaction Transaction(LOCTEXT("ApplyOpeningPresetTx", "应用门窗尺寸预设"));
		SelectedWall->Modify();
		FWallOpening Updated = SelectedWall->GetOpenings()[Properties->SelectedOpeningIndex];
		Updated.Width = static_cast<float>(Width);
		Updated.Height = static_cast<float>(Height);
		Updated.ZOffset = static_cast<float>(ZOffset);
		Updated.Shape = Shape;
		Updated.ArchSegments = Properties->OpeningArchSegments;
		Updated.bGenerateFrame = bGenerateFrame;
		Updated.FrameThickness = static_cast<float>(Properties->OpeningFrameThickness);
		Updated.FrameDepthOffset = static_cast<float>(Properties->OpeningFrameDepthOffset);
		Updated.FillType = FillType;
		Updated.DoorOpenAngle = static_cast<float>(Properties->OpeningDoorOpenAngle);
		Updated.bFlipDoorSwing = Properties->bOpeningFlipDoorSwing;
		Updated.bFillHasCollision = Properties->bOpeningFillHasCollision;
		SelectedWall->UpdateOpening(Properties->SelectedOpeningIndex, Updated);
		Properties->StatusText = FString::Printf(TEXT("已应用预设 (%d×%d, 离地 %d) 到当前门洞"), Width, Height, ZOffset);
	}
	else
	{
		Properties->StatusText = FString::Printf(TEXT("门洞预设已设为 %d×%d（离地 %d cm），点击墙面开洞"), Width, Height, ZOffset);
	}
}

bool UWorldCreationSelectTool::DeleteSelectedOpening()
{
	if (!SelectedWall || !Properties || !SelectedWall->GetOpenings().IsValidIndex(Properties->SelectedOpeningIndex))
	{
		return false;
	}

	const int32 DeletedIndex = Properties->SelectedOpeningIndex;
	FScopedTransaction Transaction(LOCTEXT("DeleteOpeningTransaction", "删除墙体门洞"));
	SelectedWall->Modify();
	SelectedWall->RemoveOpening(DeletedIndex);
	Properties->SelectedOpeningIndex = -1;
	Properties->StatusText = FString::Printf(TEXT("已删除门洞 #%d"), DeletedIndex);
	return true;
}

bool UWorldCreationSelectTool::BakeSelectedToStaticMesh(bool bReplaceOriginal, EWorldCreationBakeGrouping Grouping, bool bEnableNanite)
{
	if (!TargetWorld || SelectedActors.Num() == 0)
	{
		if (Properties) Properties->StatusText = TEXT("请先选中一个或多个建筑构件再烘焙");
		return false;
	}

	TArray<AActor*> Targets;
	for (const TObjectPtr<AActor>& Ptr : SelectedActors)
	{
		if (AActor* Act = Ptr.Get(); Act && IsValid(Act))
		{
			Targets.Add(Act);
		}
	}

	FWorldCreationBakeOptions Opts;
	Opts.DefaultAssetName = (Targets.Num() == 1)
		? FString::Printf(TEXT("SM_%s"), *Targets[0]->GetActorLabel())
		: TEXT("SM_WhiteboxSelection");
	Opts.Grouping = Grouping;
	Opts.bEnableNanite = bEnableNanite;
	Opts.bReplaceOriginalActors = bReplaceOriginal;

	FString StatusMsg;
	TArray<UStaticMesh*> BakedMeshes = FWorldCreationMeshBaker::BakeActorsGrouped(TargetWorld, Targets, Opts, &StatusMsg);
	if (BakedMeshes.Num() > 0)
	{
		if (bReplaceOriginal)
		{
			DeselectAll();
			RefreshAnchors();
		}
		if (Properties) Properties->StatusText = StatusMsg;
		return true;
	}
	if (Properties && !StatusMsg.IsEmpty()) Properties->StatusText = StatusMsg;
	return false;
}

bool UWorldCreationSelectTool::BakeAllToStaticMesh(bool bReplaceOriginal, EWorldCreationBakeGrouping Grouping, bool bEnableNanite)
{
	if (!TargetWorld) return false;

	TArray<AActor*> AllActors = FWorldCreationMeshBaker::GatherAllWorldCreationActors(TargetWorld);
	FWorldCreationBakeOptions Opts;
	Opts.DefaultAssetName = TEXT("SM_WhiteboxLevel");
	Opts.Grouping = Grouping;
	Opts.bEnableNanite = bEnableNanite;
	Opts.bReplaceOriginalActors = bReplaceOriginal;

	FString StatusMsg;
	TArray<UStaticMesh*> BakedMeshes = FWorldCreationMeshBaker::BakeActorsGrouped(TargetWorld, AllActors, Opts, &StatusMsg);
	if (BakedMeshes.Num() > 0)
	{
		if (bReplaceOriginal)
		{
			DeselectAll();
			RefreshAnchors();
		}
		if (Properties) Properties->StatusText = StatusMsg;
		return true;
	}
	if (Properties && !StatusMsg.IsEmpty()) Properties->StatusText = StatusMsg;
	return false;
}

bool UWorldCreationSelectTool::FitWallsToSelectedRoof()
{
	if (!TargetWorld || !SelectedRoof || !IsValid(SelectedRoof)) return false;
	FString Msg;
	const int32 Fitted = FWorldCreationArchitectureSolver::FitWallsToRoof(TargetWorld, SelectedRoof, true, &Msg);
	if (Properties) Properties->StatusText = Msg;
	return Fitted > 0;
}

bool UWorldCreationSelectTool::SaveSelectedAsPrefabJson()
{
	if (!GEditor || SelectedActors.Num() == 0) return false;
	IDesktopPlatform* DesktopPlatform = FDesktopPlatformModule::Get();
	if (!DesktopPlatform) return false;

	TArray<FString> OutFiles;
	const void* ParentWindow = FSlateApplication::Get().FindBestParentWindowHandleForDialogs(nullptr);
	const bool bPicked = DesktopPlatform->SaveFileDialog(
		ParentWindow,
		TEXT("保存白盒模板 / JSON 蓝图"),
		FPaths::ProjectSavedDir(),
		TEXT("WhiteboxPrefab.json"),
		TEXT("WorldCreation Blueprint (*.json)|*.json"),
		EFileDialogFlags::None,
		OutFiles);

	if (!bPicked || OutFiles.Num() == 0) return false;

	UWorldCreationSubsystem* Subsys = GEditor->GetEditorSubsystem<UWorldCreationSubsystem>();
	if (!Subsys) return false;

	TArray<AActor*> Targets;
	for (const TObjectPtr<AActor>& Ptr : SelectedActors)
	{
		if (Ptr.Get() && IsValid(Ptr.Get())) Targets.Add(Ptr.Get());
	}

	const bool bOk = Subsys->SaveActorsToJsonFile(Targets, OutFiles[0], true);
	if (Properties)
	{
		Properties->StatusText = bOk
			? FString::Printf(TEXT("已保存 %d 个构件为 JSON 模板：%s"), Targets.Num(), *FPaths::GetCleanFilename(OutFiles[0]))
			: TEXT("保存 JSON 模板失败");
	}
	return bOk;
}

bool UWorldCreationSelectTool::ImportPrefabFromJson()
{
	if (!GEditor) return false;
	IDesktopPlatform* DesktopPlatform = FDesktopPlatformModule::Get();
	if (!DesktopPlatform) return false;

	TArray<FString> OutFiles;
	const void* ParentWindow = FSlateApplication::Get().FindBestParentWindowHandleForDialogs(nullptr);
	const bool bPicked = DesktopPlatform->OpenFileDialog(
		ParentWindow,
		TEXT("导入白盒模板 / JSON 蓝图"),
		FPaths::ProjectSavedDir(),
		TEXT(""),
		TEXT("WorldCreation Blueprint (*.json)|*.json"),
		EFileDialogFlags::None,
		OutFiles);

	if (!bPicked || OutFiles.Num() == 0) return false;

	UWorldCreationSubsystem* Subsys = GEditor->GetEditorSubsystem<UWorldCreationSubsystem>();
	if (!Subsys) return false;

	const FVector ImportOffset(0.0f, 0.0f, ParentMode ? ParentMode->GetActiveWorkPlaneZ() : 0.0f);
	const int32 FloorOffset = ParentMode ? ParentMode->ActiveFloorLevel : 0;
	TArray<AActor*> Imported = Subsys->ImportBlueprintFromJsonFile(OutFiles[0], ImportOffset, 0.0f, FloorOffset);

	if (Imported.Num() > 0)
	{
		SelectedActors.Reset();
		for (AActor* Act : Imported) SelectedActors.Add(Act);
		UpdateSelectionState();
		RefreshAnchors();
		if (Properties)
		{
			Properties->StatusText = FString::Printf(TEXT("已导入白盒模板（共 %d 个构件，可直接使用 Gizmo 定位）"), Imported.Num());
		}
		return true;
	}
	if (Properties) Properties->StatusText = TEXT("导入 JSON 模板失败或文件无有效构件");
	return false;
}

void UWorldCreationSelectTool::RunLevelValidation()
{
	if (!GEditor) return;
	UWorldCreationSubsystem* Subsys = GEditor->GetEditorSubsystem<UWorldCreationSubsystem>();
	if (!Subsys) return;

	FString ReportJson;
	const FWorldCreationValidationReport Report = Subsys->ValidateLevelLayout(ReportJson);
	if (Properties)
	{
		if (Report.ErrorCount == 0 && Report.WarningCount == 0)
		{
			Properties->StatusText = FString::Printf(TEXT("白盒体检通过！共检查 %d 个构件，未发现错误或警告"), Report.TotalActorsChecked);
		}
		else
		{
			const FString FirstMsg = Report.Issues.Num() > 0 ? Report.Issues[0].Message : TEXT("");
			Properties->StatusText = FString::Printf(TEXT("体检发现 %d 错误 / %d 警告（共 %d 构件）首项：%s"),
				Report.ErrorCount, Report.WarningCount, Report.TotalActorsChecked, *FirstMsg);
		}
	}
}

bool UWorldCreationSelectTool::IsDoorModeEnabled() const
{
	return Properties && Properties->bDoorMode;
}

bool UWorldCreationSelectTool::HasSelectedOpening() const
{
	return SelectedWall && Properties && SelectedWall->GetOpenings().IsValidIndex(Properties->SelectedOpeningIndex);
}

bool UWorldCreationSelectTool::HasSelectedFloorVertex() const
{
	return SelectedFloor && SelectedActors.Num() == 1 && SelectedFloor->GetVertices().IsValidIndex(SelectedFloorVertexIndex);
}

bool UWorldCreationSelectTool::HasSelectedStairOrRamp() const
{
	return SelectedActors.Num() == 1 && (SelectedType == EBuildActorType::Stair || SelectedType == EBuildActorType::Ramp);
}

bool UWorldCreationSelectTool::HasSelectedFloor() const
{
	return SelectedFloor && SelectedActors.Num() == 1;
}

bool UWorldCreationSelectTool::HasSelectedFloorWithHoles() const
{
	return SelectedFloor && SelectedActors.Num() == 1 && SelectedFloor->GetHoles().Num() > 0;
}

void UWorldCreationSelectTool::GenerateSlabsFromWalls(bool bIsCeiling)
{
	if (!TargetWorld) return;

	// 若用户多选了 >= 3 面墙，则仅针对所选墙体生成；否则针对当前活动楼层的全部墙体
	TArray<AWorldCreationWallActor*> SelectedWalls;
	for (const TObjectPtr<AActor>& Ptr : SelectedActors)
	{
		if (AWorldCreationWallActor* W = Cast<AWorldCreationWallActor>(Ptr.Get()))
		{
			SelectedWalls.Add(W);
		}
	}

	const int32 FloorLvl = ParentMode ? ParentMode->ActiveFloorLevel : 0;
	const float WorkZ = ParentMode ? ParentMode->GetActiveWorkPlaneZ() : 0.0f;
	const float Thickness = ParentMode ? static_cast<float>(ParentMode->SavedFloorThickness) : 20.0f;
	UMaterialInterface* Mat = ParentMode ? ParentMode->SavedFloorMaterial.Get() : nullptr;

	FString StatusMsg;
	FWorldCreationArchitectureSolver::GenerateSlabsFromClosedWalls(
		TargetWorld, FloorLvl, WorkZ, Thickness, Mat, bIsCeiling,
		SelectedWalls.Num() >= 3 ? &SelectedWalls : nullptr, &StatusMsg);

	if (Properties && !StatusMsg.IsEmpty())
	{
		Properties->StatusText = StatusMsg;
	}
	RefreshAnchors();
}

bool UWorldCreationSelectTool::CutStairwellHoleForSelected()
{
	if (!TargetWorld || !HasSelectedStairOrRamp() || !SelectedActor)
	{
		if (Properties) Properties->StatusText = TEXT("请先单选一个楼梯或坡道再执行自动挖洞");
		return false;
	}

	FString StatusMsg;
	AWorldCreationFloorActor* CutFloor = FWorldCreationArchitectureSolver::CutStairwellHoleForActor(
		TargetWorld, SelectedActor, 15.0f, &StatusMsg);

	if (Properties && !StatusMsg.IsEmpty())
	{
		Properties->StatusText = StatusMsg;
	}
	return CutFloor != nullptr;
}

bool UWorldCreationSelectTool::ClearHolesOnSelectedFloor()
{
	if (!HasSelectedFloorWithHoles() || !SelectedFloor)
	{
		return false;
	}

	FScopedTransaction Transaction(LOCTEXT("ClearFloorHolesTx", "清除楼板全部洞口"));
	SelectedFloor->Modify();
	SelectedFloor->ClearHoles();
	if (Properties)
	{
		Properties->StatusText = FString::Printf(TEXT("已清除楼板 %s 的全部洞口"), *SelectedFloor->GetActorLabel());
	}
	return true;
}

bool UWorldCreationSelectTool::GenerateRailingsForSelectedStairOrRamp()
{
	if (!TargetWorld || !HasSelectedStairOrRamp() || !SelectedActor)
	{
		if (Properties) Properties->StatusText = TEXT("请先单选一个楼梯或坡道再生成护栏");
		return false;
	}

	const float RailingH = ParentMode ? static_cast<float>(ParentMode->SavedRailingHeight) : 105.0f;
	UMaterialInterface* Mat = ParentMode ? ParentMode->SavedRailingMaterial.Get() : nullptr;

	FString StatusMsg;
	TArray<AWorldCreationRailingActor*> Created = FWorldCreationArchitectureSolver::GenerateRailingsForStairOrRamp(
		TargetWorld, SelectedActor, RailingH, Mat, &StatusMsg);

	if (Properties && !StatusMsg.IsEmpty())
	{
		Properties->StatusText = StatusMsg;
	}
	RefreshAnchors();
	return Created.Num() > 0;
}

bool UWorldCreationSelectTool::GenerateRailingsForSelectedFloor(bool bOnlyHoles)
{
	if (!TargetWorld || !HasSelectedFloor() || !SelectedFloor)
	{
		if (Properties) Properties->StatusText = TEXT("请先单选一个楼板再生成护栏");
		return false;
	}

	const float RailingH = ParentMode ? static_cast<float>(ParentMode->SavedRailingHeight) : 105.0f;
	UMaterialInterface* Mat = ParentMode ? ParentMode->SavedRailingMaterial.Get() : nullptr;

	FString StatusMsg;
	TArray<AWorldCreationRailingActor*> Created = FWorldCreationArchitectureSolver::GenerateRailingsForFloor(
		TargetWorld, SelectedFloor, RailingH, Mat, bOnlyHoles, &StatusMsg);

	if (Properties && !StatusMsg.IsEmpty())
	{
		Properties->StatusText = StatusMsg;
	}
	RefreshAnchors();
	return Created.Num() > 0;
}

// ===== 射线检测 =====

FInputRayHit UWorldCreationSelectTool::FindRayHit(const FRay& WorldRay, FVector& HitPos)
{
	FCollisionObjectQueryParams QueryParams(FCollisionObjectQueryParams::AllObjects);
	FHitResult Result;
	if (TargetWorld->LineTraceSingleByObjectType(Result, WorldRay.Origin, WorldRay.PointAt(999999), QueryParams))
	{
		if (!Result.GetActor() || !Result.GetActor()->IsTemporarilyHiddenInEditor())
		{
			HitPos = Result.ImpactPoint;
			return FInputRayHit(Result.Distance);
		}
	}
	const float PlaneZ = bIsDraggingAnchor
		? DraggedAnchorOriginalPos.Z
		: (ParentMode ? ParentMode->GetActiveWorkPlaneZ() : 0.0f);
	if (FMath::Abs(WorldRay.Direction.Z) > 0.001f)
	{
		const float T = (PlaneZ - WorldRay.Origin.Z) / WorldRay.Direction.Z;
		if (T > 0.0f)
		{
			HitPos = WorldRay.Origin + WorldRay.Direction * T;
			return FInputRayHit(T);
		}
	}
	return FInputRayHit();
}

FInputRayHit UWorldCreationSelectTool::FindWallHit(const FRay& WorldRay, AWorldCreationWallActor*& OutWall)
{
	FCollisionObjectQueryParams QueryParams(FCollisionObjectQueryParams::AllObjects);
	FHitResult Result;
	if (TargetWorld->LineTraceSingleByObjectType(Result, WorldRay.Origin, WorldRay.PointAt(999999), QueryParams))
	{
		if (AWorldCreationWallActor* WallActor = Cast<AWorldCreationWallActor>(Result.GetActor()))
		{
			if (!WallActor->IsTemporarilyHiddenInEditor())
			{
				OutWall = WallActor;
				return FInputRayHit(Result.Distance);
			}
		}
	}
	OutWall = nullptr;
	return FInputRayHit();
}

// ===== 渲染 =====

static void DrawHighlightBox(FPrimitiveDrawInterface* PDI, const FVector& SP, const FVector& EP,
	float Width, float HeightMin, float HeightMax, FColor Color)
{
	const FVector Dir2D = (EP - SP).GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Dir2D).GetSafeNormal() * (Width * 0.5f + 2.0f);

	FVector V0 = SP - Right; V0.Z += HeightMin - 1.0f;
	FVector V1 = SP + Right; V1.Z += HeightMin - 1.0f;
	FVector V2 = EP + Right; V2.Z += HeightMin - 1.0f;
	FVector V3 = EP - Right; V3.Z += HeightMin - 1.0f;
	FVector V4 = SP - Right; V4.Z += HeightMax + 1.0f;
	FVector V5 = SP + Right; V5.Z += HeightMax + 1.0f;
	FVector V6 = EP + Right; V6.Z += HeightMax + 1.0f;
	FVector V7 = EP - Right; V7.Z += HeightMax + 1.0f;

	const float Thickness = 3.0f;
	PDI->DrawLine(V0, V1, Color, SDPG_Foreground, Thickness, 0.0f, true);
	PDI->DrawLine(V1, V2, Color, SDPG_Foreground, Thickness, 0.0f, true);
	PDI->DrawLine(V2, V3, Color, SDPG_Foreground, Thickness, 0.0f, true);
	PDI->DrawLine(V3, V0, Color, SDPG_Foreground, Thickness, 0.0f, true);
	PDI->DrawLine(V4, V5, Color, SDPG_Foreground, Thickness, 0.0f, true);
	PDI->DrawLine(V5, V6, Color, SDPG_Foreground, Thickness, 0.0f, true);
	PDI->DrawLine(V6, V7, Color, SDPG_Foreground, Thickness, 0.0f, true);
	PDI->DrawLine(V7, V4, Color, SDPG_Foreground, Thickness, 0.0f, true);
	PDI->DrawLine(V0, V4, Color, SDPG_Foreground, Thickness, 0.0f, true);
	PDI->DrawLine(V1, V5, Color, SDPG_Foreground, Thickness, 0.0f, true);
	PDI->DrawLine(V2, V6, Color, SDPG_Foreground, Thickness, 0.0f, true);
	PDI->DrawLine(V3, V7, Color, SDPG_Foreground, Thickness, 0.0f, true);
}

void UWorldCreationSelectTool::Render(IToolsContextRenderAPI* RenderAPI)
{
	if (ParentMode)
	{
		ParentMode->RenderWorkPlaneGrid(RenderAPI);
	}

	FPrimitiveDrawInterface* PDI = RenderAPI->GetPrimitiveDrawInterface();

	// 共享锚点
	if (Properties->bShowAnchors && PersistentAnchors.Num() > 0)
	{
		for (const FVector& AP : PersistentAnchors)
		{
			if (bHasHighlightedAnchor && AP.Equals(HighlightedAnchor))
			{
				const float BS = 25.0f;
				const FColor HC(0, 255, 100);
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

	auto DrawOpeningWireframe = [PDI](AWorldCreationWallActor* Wall, const FWallOpening& Op, FColor C, float Tk)
	{
		const float HalfT = Wall->GetWallParameters().Thickness * 0.5f;
		const float HL = Op.Width * 0.5f;
		const float H2 = Op.Height * 0.5f;
		const float WallH2 = Wall->GetWallParameters().Height * 0.5f;
		const float CenterZ = Op.ZOffset + H2 - WallH2;

		FVector CenterPos, WallDir, R;
		if (Wall->IsCurvedWall())
		{
			FVector LocalTan, LocalNorm;
			const FVector LocalPos = Wall->EvaluateLocalCenterline(Op.Position, &LocalTan, &LocalNorm);
			const FTransform Xform = Wall->GetActorTransform();
			CenterPos = Xform.TransformPosition(FVector(LocalPos.X, LocalPos.Y, CenterZ));
			WallDir = Xform.TransformVectorNoScale(LocalTan).GetSafeNormal2D();
			R = Xform.TransformVectorNoScale(LocalNorm).GetSafeNormal2D();
		}
		else
		{
			WallDir = Wall->GetWallDirection();
			const float HalfLen = Wall->GetWallLength() * 0.5f;
			const float Cx = Op.Position - HalfLen;
			R = FVector::CrossProduct(FVector::UpVector, WallDir).GetSafeNormal();
			CenterPos = Wall->GetActorLocation() + WallDir * Cx + FVector(0, 0, CenterZ);
		}

		const FVector BL = CenterPos - WallDir * HL + R * HalfT - FVector(0, 0, H2);
		const FVector BR = CenterPos + WallDir * HL + R * HalfT - FVector(0, 0, H2);
		const FVector TL = CenterPos - WallDir * HL + R * HalfT + FVector(0, 0, H2);
		const FVector TR = CenterPos + WallDir * HL + R * HalfT + FVector(0, 0, H2);
		const FVector bBL = CenterPos - WallDir * HL - R * HalfT - FVector(0, 0, H2);
		const FVector bBR = CenterPos + WallDir * HL - R * HalfT - FVector(0, 0, H2);
		const FVector bTL = CenterPos - WallDir * HL - R * HalfT + FVector(0, 0, H2);
		const FVector bTR = CenterPos + WallDir * HL - R * HalfT + FVector(0, 0, H2);

		PDI->DrawLine(BL, BR, C, SDPG_Foreground, Tk, 0, true);
		PDI->DrawLine(BR, TR, C, SDPG_Foreground, Tk, 0, true);
		PDI->DrawLine(TR, TL, C, SDPG_Foreground, Tk, 0, true);
		PDI->DrawLine(TL, BL, C, SDPG_Foreground, Tk, 0, true);
		PDI->DrawLine(bBL, bBR, C, SDPG_Foreground, Tk, 0, true);
		PDI->DrawLine(bBR, bTR, C, SDPG_Foreground, Tk, 0, true);
		PDI->DrawLine(bTR, bTL, C, SDPG_Foreground, Tk, 0, true);
		PDI->DrawLine(bTL, bBL, C, SDPG_Foreground, Tk, 0, true);
		PDI->DrawLine(BL, bBL, C, SDPG_Foreground, Tk, 0, true);
		PDI->DrawLine(BR, bBR, C, SDPG_Foreground, Tk, 0, true);
		PDI->DrawLine(TL, bTL, C, SDPG_Foreground, Tk, 0, true);
		PDI->DrawLine(TR, bTR, C, SDPG_Foreground, Tk, 0, true);
	};

	// 门洞预览
	if (bHasPreviewOpening && PreviewOpeningWall.IsValid() && Properties->bDoorMode)
	{
		AWorldCreationWallActor* Wall = PreviewOpeningWall.Get();
		bool bOverlaps = false;
		for (const FWallOpening& Existing : Wall->GetOpenings())
		{
			if (FMath::Abs(PreviewOpeningPos - Existing.Position) < (static_cast<float>(Properties->OpeningWidth) + Existing.Width) * 0.4f)
			{
				bOverlaps = true;
				break;
			}
		}
		if (!bOverlaps)
		{
			FWallOpening PreviewOp;
			PreviewOp.Position = PreviewOpeningPos;
			PreviewOp.Width = static_cast<float>(Properties->OpeningWidth);
			PreviewOp.Height = static_cast<float>(Properties->OpeningHeight);
			PreviewOp.ZOffset = static_cast<float>(Properties->OpeningZOffset);
			PreviewOp.Shape = Properties->OpeningShape;
			PreviewOp.ArchSegments = Properties->OpeningArchSegments;
			DrawOpeningWireframe(Wall, PreviewOp, FColor(0, 255, 0, 100), 3.0f);
		}
	}

	// 门洞模式 — 显示所有开口
	if (Properties->bDoorMode && TargetWorld && TargetWorld->PersistentLevel)
	{
		for (AActor* Actor : TargetWorld->PersistentLevel->Actors)
		{
			AWorldCreationWallActor* Wall = Cast<AWorldCreationWallActor>(Actor);
			if (!Wall || !IsValid(Wall) || Wall->IsTemporarilyHiddenInEditor()) continue;
			const TArray<FWallOpening>& OpeningList = Wall->GetOpenings();
			for (int32 i = 0; i < OpeningList.Num(); i++)
			{
				const bool bSelected = (Wall == SelectedWall && Properties->SelectedOpeningIndex == i);
				DrawOpeningWireframe(Wall, OpeningList[i], bSelected ? FColor(0, 255, 255) : FColor(100, 100, 255), bSelected ? 3.0f : 1.5f);
			}
		}
	}

	// 绘制所有已选中构件的高亮框（支持多选）
	const FColor Cyan(0, 255, 255);
	for (const TObjectPtr<AActor>& Ptr : SelectedActors)
	{
		AActor* Act = Ptr.Get();
		if (!Act || !IsValid(Act)) continue;

		if (AWorldCreationWallActor* W = Cast<AWorldCreationWallActor>(Act))
		{
			const FWallParameters& P = W->GetWallParameters();
			if (W->IsCurvedWall())
			{
				TArray<FVector> Pts;
				W->SampleCenterlinePoints(Pts);
				const FVector UpVec(0, 0, P.Height);
				for (int32 k = 0; k < Pts.Num() - 1; ++k)
				{
					PDI->DrawLine(Pts[k], Pts[k + 1], Cyan, SDPG_Foreground, 3.0f, 0.0f, true);
					PDI->DrawLine(Pts[k] + UpVec, Pts[k + 1] + UpVec, Cyan, SDPG_Foreground, 3.0f, 0.0f, true);
				}
				if (Pts.Num() >= 2)
				{
					PDI->DrawLine(Pts[0], Pts[0] + UpVec, Cyan, SDPG_Foreground, 3.0f, 0.0f, true);
					PDI->DrawLine(Pts.Last(), Pts.Last() + UpVec, Cyan, SDPG_Foreground, 3.0f, 0.0f, true);
				}
			}
			else
			{
				DrawHighlightBox(PDI, P.StartPoint, P.EndPoint, P.Thickness, 0, P.Height, Cyan);
			}
		}
		else if (AWorldCreationStairActor* S = Cast<AWorldCreationStairActor>(Act))
		{
			const FStairParameters& P = S->GetStairParameters();
			DrawHighlightBox(PDI, P.StartPoint, P.EndPoint, P.Width, 0, P.TotalHeight, Cyan);
		}
		else if (AWorldCreationRampActor* R = Cast<AWorldCreationRampActor>(Act))
		{
			const FRampParameters& P = R->GetRampParameters();
			const float ZMin = FMath::Min(P.StartHeight, P.EndHeight);
			const float ZMax = FMath::Max(P.StartHeight, P.EndHeight);
			DrawHighlightBox(PDI, P.StartPoint, P.EndPoint, P.Width, ZMin, ZMax, Cyan);
		}
		else if (AWorldCreationBlockActor* Block = Cast<AWorldCreationBlockActor>(Act))
		{
			const FBlockParameters& P = Block->GetBlockParameters();
			const FTransform Xform = Block->GetActorTransform();
			const float HX = P.Width * 0.5f + 2.0f;
			const float HY = P.Depth * 0.5f + 2.0f;
			const float H = P.Height + 1.0f;
			const FVector VB[4] = {
				Xform.TransformPosition(FVector(-HX, -HY, -1.0f)),
				Xform.TransformPosition(FVector( HX, -HY, -1.0f)),
				Xform.TransformPosition(FVector( HX,  HY, -1.0f)),
				Xform.TransformPosition(FVector(-HX,  HY, -1.0f))
			};
			const FVector VT[4] = {
				Xform.TransformPosition(FVector(-HX, -HY, H)),
				Xform.TransformPosition(FVector( HX, -HY, H)),
				Xform.TransformPosition(FVector( HX,  HY, H)),
				Xform.TransformPosition(FVector(-HX,  HY, H))
			};
			for (int32 i = 0; i < 4; ++i)
			{
				const int32 Next = (i + 1) % 4;
				PDI->DrawLine(VB[i], VB[Next], Cyan, SDPG_Foreground, 3.0f, 0.0f, true);
				PDI->DrawLine(VT[i], VT[Next], Cyan, SDPG_Foreground, 3.0f, 0.0f, true);
				PDI->DrawLine(VB[i], VT[i], Cyan, SDPG_Foreground, 3.0f, 0.0f, true);
			}
		}
		else if (AWorldCreationRailingActor* Rl = Cast<AWorldCreationRailingActor>(Act))
		{
			const FRailingParameters& P = Rl->GetRailingParameters();
			const FVector S3D(P.StartPoint.X, P.StartPoint.Y, P.StartPoint.Z + P.StartZOffset);
			const FVector E3D(P.EndPoint.X, P.EndPoint.Y, P.EndPoint.Z + P.EndZOffset);
			const float H = P.RailingHeight;
			PDI->DrawLine(S3D, E3D, Cyan, SDPG_Foreground, 3.0f, 0.0f, true);
			PDI->DrawLine(S3D + FVector(0, 0, H), E3D + FVector(0, 0, H), Cyan, SDPG_Foreground, 3.5f, 0.0f, true);
			PDI->DrawLine(S3D, S3D + FVector(0, 0, H), Cyan, SDPG_Foreground, 3.0f, 0.0f, true);
			PDI->DrawLine(E3D, E3D + FVector(0, 0, H), Cyan, SDPG_Foreground, 3.0f, 0.0f, true);
		}
		else if (AWorldCreationFloorActor* F = Cast<AWorldCreationFloorActor>(Act))
		{
			const TArray<FVector>& Verts = F->GetVertices();
			const FFloorParameters& FP = F->GetFloorParameters();
			const float TopZ = FP.Height + 1.0f;
			const float BotZ = FP.Height - FP.Thickness - 1.0f;
			for (int32 i = 0; i < Verts.Num(); i++)
			{
				const FVector& A = Verts[i];
				const FVector& B = Verts[(i + 1) % Verts.Num()];
				PDI->DrawLine(FVector(A.X, A.Y, TopZ), FVector(B.X, B.Y, TopZ), Cyan, SDPG_Foreground, 3.0f, 0.0f, true);
				PDI->DrawLine(FVector(A.X, A.Y, BotZ), FVector(B.X, B.Y, BotZ), Cyan, SDPG_Foreground, 2.0f, 0.0f, true);
				PDI->DrawLine(FVector(A.X, A.Y, BotZ), FVector(A.X, A.Y, TopZ), Cyan, SDPG_Foreground, 2.0f, 0.0f, true);
			}

			// 绘制楼板已有洞口轮廓（品红色）
			for (const FFloorHole& Hole : F->GetHoles())
			{
				const int32 HN = Hole.Vertices.Num();
				for (int32 h = 0; h < HN; ++h)
				{
					const FVector& HA = Hole.Vertices[h];
					const FVector& HB = Hole.Vertices[(h + 1) % HN];
					PDI->DrawLine(FVector(HA.X, HA.Y, TopZ), FVector(HB.X, HB.Y, TopZ), FColor::Magenta, SDPG_Foreground, 2.5f, 0.0f, true);
				}
			}

			// 单选楼板时绘制可拖拽顶点与边中点插入柄
			if (SelectedActors.Num() == 1 && !Properties->bDoorMode)
			{
				for (int32 i = 0; i < Verts.Num(); ++i)
				{
					const FVector VTop(Verts[i].X, Verts[i].Y, TopZ);
					const bool bSelectedV = (i == SelectedFloorVertexIndex);
					const bool bHoveredV = (i == HoveredFloorVertexIndex);
					const FColor VColor = bSelectedV ? FColor::Red : (bHoveredV ? FColor::Green : FColor::Yellow);
					PDI->DrawPoint(VTop, VColor, (bSelectedV || bHoveredV) ? 14.0f : 10.0f, SDPG_Foreground);

					// 边中点插入柄（绿色小十字）
					const FVector& Next = Verts[(i + 1) % Verts.Num()];
					const FVector Mid((Verts[i].X + Next.X) * 0.5f, (Verts[i].Y + Next.Y) * 0.5f, TopZ);
					const bool bHoveredMid = (i == HoveredFloorEdgeIndex);
					const float CrossSize = bHoveredMid ? 12.0f : 7.0f;
					const FColor MidCol = bHoveredMid ? FColor(0, 255, 100) : FColor(80, 200, 120);
					PDI->DrawLine(Mid + FVector(CrossSize, 0, 0), Mid - FVector(CrossSize, 0, 0), MidCol, SDPG_Foreground, 2.0f, 0.0f, true);
					PDI->DrawLine(Mid + FVector(0, CrossSize, 0), Mid - FVector(0, CrossSize, 0), MidCol, SDPG_Foreground, 2.0f, 0.0f, true);
				}
			}
		}
		else if (AWorldCreationRoofActor* Rf = Cast<AWorldCreationRoofActor>(Act))
		{
			const TArray<FVector>& Verts = Rf->GetBaseVertices();
			const float BaseZ = Rf->GetRoofParameters().BaseZ;
			for (int32 i = 0; i < Verts.Num(); ++i)
			{
				const FVector& A = Verts[i];
				const FVector& B = Verts[(i + 1) % Verts.Num()];
				PDI->DrawLine(FVector(A.X, A.Y, BaseZ), FVector(B.X, B.Y, BaseZ), Cyan, SDPG_Foreground, 3.0f, 0.0f, true);
			}
			FVector RidgeA, RidgeB;
			if (Rf->GetRidgeSegmentWorld(RidgeA, RidgeB))
			{
				PDI->DrawLine(RidgeA, RidgeB, FColor::Yellow, SDPG_Foreground, 3.5f, 0.0f, true);
			}
		}
	}
}

void UWorldCreationSelectTool::DrawHUD(FCanvas* Canvas, IToolsContextRenderAPI* RenderAPI)
{
	if (!Canvas) return;

	// 1. 视口框选矩形叠加绘制
	if (bIsBoxSelecting && FVector2D::Distance(BoxStartScreenPos, BoxCurrentScreenPos) >= 4.0f)
	{
		const float DPIScale = FMath::Max(Canvas->GetDPIScale(), 0.01f);
		const FVector2D MinPt(
			FMath::Min(BoxStartScreenPos.X, BoxCurrentScreenPos.X) / DPIScale,
			FMath::Min(BoxStartScreenPos.Y, BoxCurrentScreenPos.Y) / DPIScale);
		const FVector2D MaxPt(
			FMath::Max(BoxStartScreenPos.X, BoxCurrentScreenPos.X) / DPIScale,
			FMath::Max(BoxStartScreenPos.Y, BoxCurrentScreenPos.Y) / DPIScale);
		const FVector2D Size = MaxPt - MinPt;

		FCanvasTileItem FillTile(MinPt, Size, bBoxSubtractMode ? FLinearColor(1.0f, 0.25f, 0.2f, 0.16f) : FLinearColor(0.15f, 0.65f, 1.0f, 0.16f));
		FillTile.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(FillTile);

		const FLinearColor BorderCol = bBoxSubtractMode ? FLinearColor(1.0f, 0.35f, 0.3f, 0.9f) : FLinearColor(0.25f, 0.85f, 1.0f, 0.95f);
		FCanvasLineItem TopLine(MinPt, FVector2D(MaxPt.X, MinPt.Y)); TopLine.SetColor(BorderCol); TopLine.LineThickness = 1.5f;
		FCanvasLineItem BotLine(FVector2D(MinPt.X, MaxPt.Y), MaxPt); BotLine.SetColor(BorderCol); BotLine.LineThickness = 1.5f;
		FCanvasLineItem LeftLine(MinPt, FVector2D(MinPt.X, MaxPt.Y)); LeftLine.SetColor(BorderCol); LeftLine.LineThickness = 1.5f;
		FCanvasLineItem RightLine(FVector2D(MaxPt.X, MinPt.Y), MaxPt); RightLine.SetColor(BorderCol); RightLine.LineThickness = 1.5f;
		Canvas->DrawItem(TopLine);
		Canvas->DrawItem(BotLine);
		Canvas->DrawItem(LeftLine);
		Canvas->DrawItem(RightLine);
	}

	// 2. 选中单个楼梯或坡道时实时显示坡度与踏步校验 HUD
	UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
	if (!Font) return;

	if (SelectedActors.Num() == 1 && SelectedStair && IsValid(SelectedStair))
	{
		const FStairParameters& P = SelectedStair->GetStairParameters();
		const float Run = FMath::Max(FVector::Dist2D(P.StartPoint, P.EndPoint), 1.0f);
		const float Rise = FMath::Max(P.TotalHeight, 1.0f);
		const int32 Steps = FMath::Max(P.StepCount, 1);
		const float SlopeDeg = FMath::RadiansToDegrees(FMath::Atan2(Rise, Run));
		const float RiserH = Rise / static_cast<float>(Steps);
		const float TreadD = Run / static_cast<float>(Steps);
		const bool bTooSteep = (SlopeDeg > 44.7f || RiserH > 22.0f || TreadD < 20.0f);
		const FLinearColor Col = bTooSteep ? FLinearColor(1.0f, 0.3f, 0.25f) : FLinearColor(0.45f, 1.0f, 0.55f);

		const FString Line1 = FString::Printf(TEXT("楼梯校验 | 坡度: %.1f°%s | 水平跨距: %.0f cm | 总高: %.0f cm"),
			SlopeDeg, bTooSteep ? TEXT(" [偏陡警告!]") : TEXT(" [通行良好]"), Run, Rise);
		const FString Line2 = FString::Printf(TEXT("单级踏步: 高 %.1f cm × 深 %.1f cm（共 %d 级）"), RiserH, TreadD, Steps);
		Canvas->DrawShadowedString(20.0f, 60.0f, *Line1, Font, Col);
		Canvas->DrawShadowedString(20.0f, 80.0f, *Line2, Font, FLinearColor::White);
	}
	else if (SelectedActors.Num() == 1 && SelectedRamp && IsValid(SelectedRamp))
	{
		const FRampParameters& P = SelectedRamp->GetRampParameters();
		const float Run = FMath::Max(FVector::Dist2D(P.StartPoint, P.EndPoint), 1.0f);
		const float DeltaZ = FMath::Abs(P.EndHeight - P.StartHeight);
		const float SlopeDeg = FMath::RadiansToDegrees(FMath::Atan2(DeltaZ, Run));
		const bool bTooSteep = (SlopeDeg > 44.7f);
		const FLinearColor Col = bTooSteep ? FLinearColor(1.0f, 0.3f, 0.25f) : FLinearColor(0.45f, 1.0f, 0.55f);

		const FString Line1 = FString::Printf(TEXT("坡道校验 | 坡度: %.1f°%s | 水平长: %.0f cm | 高差: %.0f cm"),
			SlopeDeg, bTooSteep ? TEXT(" [超过 UE 44.7° 最大可行走坡度!]") : TEXT(" [可正常行走]"), Run, DeltaZ);
		Canvas->DrawShadowedString(20.0f, 60.0f, *Line1, Font, Col);
	}
}

void UWorldCreationSelectTool::DrawAnchorCross(FPrimitiveDrawInterface* PDI, const FVector& Pos, FColor Col) const
{
	const float S = 15.0f;
	PDI->DrawLine(Pos + FVector( S,  S, 0), Pos + FVector(-S, -S, 0), Col, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(Pos + FVector( S, -S, 0), Pos + FVector(-S,  S, 0), Col, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(Pos + FVector( S, 0, 0), Pos + FVector(-S, 0, 0), Col, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(Pos + FVector(0,  S, 0), Pos + FVector(0, -S, 0), Col, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawPoint(Pos, Col, 6.0f, SDPG_Foreground);
}

FInputRayHit UWorldCreationSelectTool::ShouldRespondToMouseWheel(const FInputDeviceRay& CurrentPos)
{
	if (!Properties || (!Properties->bHasWallSelected && !SelectedStair) || !FSlateApplication::IsInitialized())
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

void UWorldCreationSelectTool::OnMouseWheelScrollUp(const FInputDeviceRay& CurrentPos)
{
	HandleWheelAdjust(1);
}

void UWorldCreationSelectTool::OnMouseWheelScrollDown(const FInputDeviceRay& CurrentPos)
{
	HandleWheelAdjust(-1);
}

void UWorldCreationSelectTool::HandleWheelAdjust(int32 Direction)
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

void UWorldCreationSelectTool::AdjustWidth(int32 Direction)
{
	ApplyStepAdjust(Direction, true);
}

void UWorldCreationSelectTool::AdjustHeight(int32 Direction)
{
	ApplyStepAdjust(Direction, false);
}

void UWorldCreationSelectTool::ApplyStepAdjust(int32 Direction, bool bWidth)
{
	if (!Properties || SelectedActors.Num() == 0)
	{
		return;
	}

	constexpr int32 Step = 10;
	bool bChanged = false;

	FScopedTransaction Transaction(bWidth
		? LOCTEXT("StepAdjustWidthTx", "步进调整宽度")
		: LOCTEXT("StepAdjustHeightTx", "步进调整高度"));

	TArray<AWorldCreationWallActor*> AdjustedWalls;
	TArray<AActor*> AdjustedOthers;
	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		for (const TObjectPtr<AActor>& Ptr : SelectedActors)
		{
			if (AWorldCreationWallActor* Wall = Cast<AWorldCreationWallActor>(Ptr.Get()))
			{
				Wall->Modify();
				FWallParameters P = Wall->GetWallParameters();
				if (bWidth)
				{
					const float NewValue = static_cast<float>(FMath::Clamp(FMath::RoundToInt(P.Thickness) + Direction * Step, 1, 500));
					if (FMath::IsNearlyEqual(NewValue, P.Thickness)) continue;
					P.Thickness = NewValue;
				}
				else
				{
					const float NewValue = static_cast<float>(FMath::Clamp(FMath::RoundToInt(P.Height) + Direction * Step, 10, 1000));
					if (FMath::IsNearlyEqual(NewValue, P.Height)) continue;
					P.Height = NewValue;
				}
				Wall->SetWallParameters(P);
				AdjustedWalls.Add(Wall);
				bChanged = true;
			}
			else if (AWorldCreationStairActor* Stair = Cast<AWorldCreationStairActor>(Ptr.Get()))
			{
				Stair->Modify();
				FStairParameters P = Stair->GetStairParameters();
				if (bWidth)
				{
					const float NewValue = static_cast<float>(FMath::Clamp(FMath::RoundToInt(P.Width) + Direction * Step, 10, 1000));
					if (FMath::IsNearlyEqual(NewValue, P.Width)) continue;
					P.Width = NewValue;
				}
				else
				{
					const float NewValue = static_cast<float>(FMath::Clamp(FMath::RoundToInt(P.TotalHeight) + Direction * Step, 10, 500));
					if (FMath::IsNearlyEqual(NewValue, P.TotalHeight)) continue;
					P.TotalHeight = NewValue;
				}
				Stair->SetStairParameters(P);
				AdjustedOthers.Add(Stair);
				bChanged = true;
			}
		}
	}

	if (!bChanged)
	{
		Transaction.Cancel();
		return;
	}

	if (AdjustedWalls.Num() > 0)
	{
		if (TargetWorld)
		{
			AWorldCreationWallActor::UpdateWallsAndNeighborsBatch(AdjustedWalls, TargetWorld);
		}
		else
		{
			for (AWorldCreationWallActor* Wall : AdjustedWalls)
			{
				UWorldCreationEditorMode::RebuildBuildActorMesh(Wall);
			}
		}
	}
	for (AActor* Actor : AdjustedOthers)
	{
		UWorldCreationEditorMode::RebuildBuildActorMesh(Actor);
	}

	SyncParamsFromSelectedActor();
	if (SelectedWall)
	{
		Properties->WallLength = SelectedWall->GetWallArcLength();
	}
	Properties->StatusText = bWidth
		? FString::Printf(TEXT("已按 %d cm 步进调整宽度"), Step)
		: FString::Printf(TEXT("已按 %d cm 步进调整高度"), Step);
	NotifyOfPropertyChangeByTool(Properties);
}

void UWorldCreationSelectTool::OnPropertyModified(UObject* PropertySet, FProperty* Property)
{
	if (PropertySet != Properties) return;

	const FName PropName = Property ? Property->GetFName() : NAME_None;

	// 仅在锚点显示开关变化时刷新/清空锚点，避免每次属性修改都触发全场景扫描
	if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, bShowAnchors))
	{
		if (Properties->bShowAnchors) RefreshAnchors();
		else
		{
			PersistentAnchors.Empty();
			AnchorGrid.Reset();
		}
	}

	// 门洞模式切换
	if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, bDoorMode))
	{
		if (!Properties->bDoorMode) Properties->SelectedOpeningIndex = -1;
		Properties->StatusText = Properties->bDoorMode
			? TEXT("门洞模式：点击墙面开洞，或从上方快捷栏套用标准门窗预设")
			: TEXT("点击选中（Shift 多选 / Delete 删除 / Ctrl+Z 撤回）");
	}

	// 保存到 EditorMode
	if (ParentMode)
	{
		ParentMode->SavedSelectShowAnchors = Properties->bShowAnchors;
		ParentMode->SavedSelectEnableLengthSnap = Properties->bEnableLengthSnap;
		ParentMode->SavedSelectSnapLength = Properties->SnapLength;
		ParentMode->SavedSelectDoorMode = Properties->bDoorMode;
		ParentMode->SavedSelectOpeningWidth = Properties->OpeningWidth;
		ParentMode->SavedSelectOpeningHeight = Properties->OpeningHeight;
		ParentMode->SavedSelectOpeningZOffset = Properties->OpeningZOffset;
		ParentMode->SavedSelectOpeningShape = Properties->OpeningShape;
		ParentMode->SavedSelectOpeningArchSegments = Properties->OpeningArchSegments;
		ParentMode->SavedSelectOpeningGenerateFrame = Properties->bOpeningGenerateFrame;
		ParentMode->SavedSelectOpeningFrameThickness = Properties->OpeningFrameThickness;
		ParentMode->SavedSelectOpeningFrameDepthOffset = Properties->OpeningFrameDepthOffset;
		ParentMode->SavedSelectOpeningFillType = Properties->OpeningFillType;
		ParentMode->SavedSelectOpeningDoorOpenAngle = Properties->OpeningDoorOpenAngle;
		ParentMode->SavedSelectOpeningFlipDoorSwing = Properties->bOpeningFlipDoorSwing;
		ParentMode->SavedSelectOpeningFillHasCollision = Properties->bOpeningFillHasCollision;
		ParentMode->SavedWallHeight = Properties->WallHeight;
		ParentMode->SavedWallThickness = Properties->WallThickness;
		ParentMode->SavedWallMaterial = Properties->WallMaterial;
		ParentMode->SavedWallOuterMaterial = Properties->WallOuterMaterial;
		ParentMode->SavedWallInnerMaterial = Properties->WallInnerMaterial;
		ParentMode->SavedCloseThreshold = Properties->CloseThreshold;
		ParentMode->SaveSettingsToConfig();
	}

	// 门洞参数修改
	if (Properties->bDoorMode)
	{
		if (SelectedWall && SelectedWall->GetOpenings().IsValidIndex(Properties->SelectedOpeningIndex))
		{
			if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, OpeningWidth) ||
				PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, OpeningHeight) ||
				PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, OpeningZOffset) ||
				PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, OpeningShape) ||
				PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, OpeningArchSegments) ||
				PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, bOpeningGenerateFrame) ||
				PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, OpeningFrameThickness) ||
				PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, OpeningFrameDepthOffset) ||
				PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, OpeningFillType) ||
				PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, OpeningDoorOpenAngle) ||
				PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, bOpeningFlipDoorSwing) ||
				PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, bOpeningFillHasCollision))
			{
				FScopedTransaction Transaction(LOCTEXT("ModifyOpeningTransaction", "修改墙体门洞参数"));
				SelectedWall->Modify();
				FWallOpening Updated = SelectedWall->GetOpenings()[Properties->SelectedOpeningIndex];
				Updated.Width = static_cast<float>(Properties->OpeningWidth);
				Updated.Height = static_cast<float>(Properties->OpeningHeight);
				Updated.ZOffset = static_cast<float>(Properties->OpeningZOffset);
				Updated.Shape = Properties->OpeningShape;
				Updated.ArchSegments = Properties->OpeningArchSegments;
				Updated.bGenerateFrame = Properties->bOpeningGenerateFrame;
				Updated.FrameThickness = static_cast<float>(Properties->OpeningFrameThickness);
				Updated.FrameDepthOffset = static_cast<float>(Properties->OpeningFrameDepthOffset);
				Updated.FillType = Properties->OpeningFillType;
				Updated.DoorOpenAngle = static_cast<float>(Properties->OpeningDoorOpenAngle);
				Updated.bFlipDoorSwing = Properties->bOpeningFlipDoorSwing;
				Updated.bFillHasCollision = Properties->bOpeningFillHasCollision;
				SelectedWall->UpdateOpening(Properties->SelectedOpeningIndex, Updated);
			}
		}
		return;
	}

	// 批量修改已选中的墙体参数
	if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallHeight) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallThickness) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallMaterial) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallOuterMaterial) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallInnerMaterial) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallFrameMaterial) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallLeafMaterial) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, bWallIsCurved) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallCurveArcOffset) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallArcSegments) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallTopProfile) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallEndHeight) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallPeakOffsetRatio) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallPeakHeight))
	{
		FScopedTransaction Transaction(LOCTEXT("BatchModifyWallTransaction", "批量修改墙体参数"));
		TArray<AWorldCreationWallActor*> ModifiedWalls;
		{
			const FWorldCreationRebuildSuppressor SuppressRebuild;
			for (const TObjectPtr<AActor>& Ptr : SelectedActors)
			{
				if (AWorldCreationWallActor* W = Cast<AWorldCreationWallActor>(Ptr.Get()))
				{
					W->Modify();
					FWallParameters P = W->GetWallParameters();
					if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallHeight)) P.Height = static_cast<float>(Properties->WallHeight);
					if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallThickness)) P.Thickness = static_cast<float>(Properties->WallThickness);
					if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallMaterial)) P.WallMaterial = Properties->WallMaterial;
					if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallOuterMaterial)) P.OuterMaterial = Properties->WallOuterMaterial;
					if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallInnerMaterial)) P.InnerMaterial = Properties->WallInnerMaterial;
					if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallFrameMaterial)) P.FrameMaterial = Properties->WallFrameMaterial;
					if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallLeafMaterial)) P.LeafMaterial = Properties->WallLeafMaterial;
					if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, bWallIsCurved)) P.bIsCurved = Properties->bWallIsCurved;
					if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallCurveArcOffset)) P.CurveArcOffset = static_cast<float>(Properties->WallCurveArcOffset);
					if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallArcSegments)) P.ArcSegments = Properties->WallArcSegments;
					if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallTopProfile)) P.TopProfile = Properties->WallTopProfile;
					if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallEndHeight)) P.EndHeight = static_cast<float>(Properties->WallEndHeight);
					if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallPeakOffsetRatio)) P.PeakOffsetRatio = Properties->WallPeakOffsetRatio;
					if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, WallPeakHeight)) P.PeakHeight = static_cast<float>(Properties->WallPeakHeight);
					W->SetWallParameters(P);
					ModifiedWalls.Add(W);
				}
			}
		}
		if (ModifiedWalls.Num() > 0)
		{
			if (TargetWorld)
			{
				AWorldCreationWallActor::UpdateWallsAndNeighborsBatch(ModifiedWalls, TargetWorld);
			}
			else
			{
				for (AWorldCreationWallActor* W : ModifiedWalls)
				{
					UWorldCreationEditorMode::RebuildBuildActorMesh(W);
				}
			}
		}
		if (SelectedWall)
		{
			Properties->WallLength = SelectedWall->GetWallArcLength();
			Properties->bSelectedWallIsCurved = SelectedWall->IsCurvedWall();
		}
		return;
	}

	// 批量修改已选中的楼梯参数
	if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairShape) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairStyle) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairSlabThickness) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, bStairTurnRight) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairLandingDepth) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairWellGap) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairOuterRadius) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairSweepAngle) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairWidth) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairHeight) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StepCount) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairMaterial))
	{
		FScopedTransaction Transaction(LOCTEXT("BatchModifyStairTransaction", "批量修改楼梯参数"));
		for (const TObjectPtr<AActor>& Ptr : SelectedActors)
		{
			if (AWorldCreationStairActor* S = Cast<AWorldCreationStairActor>(Ptr.Get()))
			{
				S->Modify();
				FStairParameters P = S->GetStairParameters();
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairShape)) P.Shape = Properties->StairShape;
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairStyle)) P.Style = Properties->StairStyle;
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairSlabThickness)) P.SlabThickness = static_cast<float>(Properties->StairSlabThickness);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, bStairTurnRight)) P.bTurnRight = Properties->bStairTurnRight;
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairLandingDepth)) P.LandingDepth = static_cast<float>(Properties->StairLandingDepth);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairWellGap)) P.WellGap = static_cast<float>(Properties->StairWellGap);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairOuterRadius)) P.OuterRadius = static_cast<float>(Properties->StairOuterRadius);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairSweepAngle)) P.TotalSweepAngle = static_cast<float>(Properties->StairSweepAngle);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairWidth)) P.Width = static_cast<float>(Properties->StairWidth);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairHeight)) P.TotalHeight = static_cast<float>(Properties->StairHeight);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StepCount)) P.StepCount = Properties->StepCount;
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, StairMaterial)) P.StairMaterial = Properties->StairMaterial;
				S->SetStairParameters(P);
			}
		}
		return;
	}

	// 批量修改已选中的坡道参数
	if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RampWidth) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RampStartHeight) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RampEndHeight) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RampMaterial))
	{
		FScopedTransaction Transaction(LOCTEXT("BatchModifyRampTransaction", "批量修改坡道参数"));
		for (const TObjectPtr<AActor>& Ptr : SelectedActors)
		{
			if (AWorldCreationRampActor* R = Cast<AWorldCreationRampActor>(Ptr.Get()))
			{
				R->Modify();
				FRampParameters P = R->GetRampParameters();
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RampWidth)) P.Width = static_cast<float>(Properties->RampWidth);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RampStartHeight)) P.StartHeight = static_cast<float>(Properties->RampStartHeight);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RampEndHeight)) P.EndHeight = static_cast<float>(Properties->RampEndHeight);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RampMaterial)) P.RampMaterial = Properties->RampMaterial;
				R->SetRampParameters(P);
			}
		}
		return;
	}

	// 批量修改已选中的楼板参数
	if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, FloorThickness) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, FloorHeight) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, FloorMaterial))
	{
		FScopedTransaction Transaction(LOCTEXT("BatchModifyFloorTransaction", "批量修改楼板参数"));
		for (const TObjectPtr<AActor>& Ptr : SelectedActors)
		{
			if (AWorldCreationFloorActor* F = Cast<AWorldCreationFloorActor>(Ptr.Get()))
			{
				F->Modify();
				FFloorParameters P = F->GetFloorParameters();
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, FloorThickness)) P.Thickness = static_cast<float>(Properties->FloorThickness);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, FloorHeight)) P.Height = static_cast<float>(Properties->FloorHeight);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, FloorMaterial)) P.FloorMaterial = Properties->FloorMaterial;
				F->SetFloorParameters(P);
			}
		}
		return;
	}

	// 批量修改已选中的柱/过梁/掩体参数
	if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, BlockShape) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, BlockWidth) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, BlockDepth) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, BlockHeight) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, BlockZOffset) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, BlockCylinderSides) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, BlockMaterial))
	{
		FScopedTransaction Transaction(LOCTEXT("BatchModifyBlockTransaction", "批量修改柱/过梁/掩体参数"));
		for (const TObjectPtr<AActor>& Ptr : SelectedActors)
		{
			if (AWorldCreationBlockActor* B = Cast<AWorldCreationBlockActor>(Ptr.Get()))
			{
				B->Modify();
				FBlockParameters P = B->GetBlockParameters();
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, BlockShape)) P.Shape = Properties->BlockShape;
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, BlockWidth)) P.Width = static_cast<float>(Properties->BlockWidth);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, BlockDepth)) P.Depth = static_cast<float>(Properties->BlockDepth);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, BlockHeight)) P.Height = static_cast<float>(Properties->BlockHeight);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, BlockZOffset)) P.ZOffset = static_cast<float>(Properties->BlockZOffset);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, BlockCylinderSides)) P.CylinderSides = Properties->BlockCylinderSides;
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, BlockMaterial)) P.BlockMaterial = Properties->BlockMaterial;
				B->SetBlockParameters(P);
			}
		}
		return;
	}

	// 批量修改已选中的护栏参数
	if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RailingHeight) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RailingPostSpacing) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RailingHandrailWidth) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, bRailingMiddleRail) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, bRailingBottomRail) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RailingMaterial))
	{
		FScopedTransaction Transaction(LOCTEXT("BatchModifyRailingTransaction", "批量修改护栏参数"));
		for (const TObjectPtr<AActor>& Ptr : SelectedActors)
		{
			if (AWorldCreationRailingActor* Rl = Cast<AWorldCreationRailingActor>(Ptr.Get()))
			{
				Rl->Modify();
				FRailingParameters P = Rl->GetRailingParameters();
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RailingHeight)) P.RailingHeight = static_cast<float>(Properties->RailingHeight);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RailingPostSpacing)) P.PostSpacing = static_cast<float>(Properties->RailingPostSpacing);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RailingHandrailWidth)) P.HandrailWidth = static_cast<float>(Properties->RailingHandrailWidth);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, bRailingMiddleRail)) P.bIncludeMiddleRail = Properties->bRailingMiddleRail;
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, bRailingBottomRail)) P.bIncludeBottomRail = Properties->bRailingBottomRail;
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RailingMaterial)) P.RailingMaterial = Properties->RailingMaterial;
				Rl->SetRailingParameters(P);
			}
		}
		return;
	}

	// 批量修改已选中的屋顶参数
	if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RoofType) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RoofBaseZ) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RoofPitchAngle) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RoofOrientationYaw) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RoofOverhang) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RoofThickness) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RoofParapetHeight) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RoofMaterial) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RoofFasciaMaterial))
	{
		FScopedTransaction Transaction(LOCTEXT("BatchModifyRoofTransaction", "批量修改屋顶参数"));
		for (const TObjectPtr<AActor>& Ptr : SelectedActors)
		{
			if (AWorldCreationRoofActor* Rf = Cast<AWorldCreationRoofActor>(Ptr.Get()))
			{
				Rf->Modify();
				FRoofParameters P = Rf->GetRoofParameters();
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RoofType)) P.RoofType = Properties->RoofType;
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RoofBaseZ)) P.BaseZ = static_cast<float>(Properties->RoofBaseZ);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RoofPitchAngle)) P.PitchAngle = static_cast<float>(Properties->RoofPitchAngle);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RoofOrientationYaw)) P.OrientationYaw = static_cast<float>(Properties->RoofOrientationYaw);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RoofOverhang)) P.Overhang = static_cast<float>(Properties->RoofOverhang);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RoofThickness)) P.RoofThickness = static_cast<float>(Properties->RoofThickness);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RoofParapetHeight)) P.ParapetHeight = static_cast<float>(Properties->RoofParapetHeight);
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RoofMaterial)) P.RoofMaterial = Properties->RoofMaterial;
				if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationSelectToolProperties, RoofFasciaMaterial)) P.FasciaMaterial = Properties->RoofFasciaMaterial;
				Rf->SetRoofParameters(P);
			}
		}
		return;
	}
}

#undef LOCTEXT_NAMESPACE
