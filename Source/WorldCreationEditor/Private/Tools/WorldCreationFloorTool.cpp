// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationFloorTool.h"
#include "WorldCreationEditorMode.h"
#include "WorldCreationArchitectureSolver.h"
#include "WorldCreationWallActor.h"
#include "WorldCreationMeshBuilder.h"
#include "InteractiveToolManager.h"
#include "BaseBehaviors/ClickDragBehavior.h"
#include "BaseBehaviors/MouseHoverBehavior.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "CollisionQueryParams.h"
#include "EngineUtils.h"
#include "ScopedTransaction.h"

#define LOCTEXT_NAMESPACE "WorldCreationFloorTool"

// ===== Properties =====

UWorldCreationFloorToolProperties::UWorldCreationFloorToolProperties()
{
	FloorThickness = 20;
	FloorHeight = 0;
	FloorMaterial = nullptr;
	bEnableGridSnap = true;
	GridSize = 10;
	bSnapToWallTops = true;
	SnapAnchorThreshold = 30;
	bCutHoleMode = false;
	VertexCount = 0;
	StatusText = TEXT("点击放置第一个顶点（Enter 闭合 / Backspace 回退 / Esc 取消）");
}

// ===== Tool Builder =====

UInteractiveTool* UWorldCreationFloorToolBuilder::BuildTool(const FToolBuilderState& SceneState) const
{
	UWorldCreationFloorTool* NewTool = NewObject<UWorldCreationFloorTool>(SceneState.ToolManager);
	NewTool->SetWorld(SceneState.World);
	NewTool->SetParentMode(ParentMode);
	return NewTool;
}

// ===== Tool =====

void UWorldCreationFloorTool::SetWorld(UWorld* World)
{
	TargetWorld = World;
}

void UWorldCreationFloorTool::SetParentMode(UWorldCreationEditorMode* InMode)
{
	ParentMode = InMode;
}

void UWorldCreationFloorTool::Setup()
{
	UInteractiveTool::Setup();

	Properties = NewObject<UWorldCreationFloorToolProperties>(this);
	AddToolPropertySource(Properties);

	// 从持久化参数恢复
	if (ParentMode)
	{
		Properties->FloorThickness = ParentMode->SavedFloorThickness;
		Properties->FloorHeight = FMath::RoundToInt(ParentMode->GetActiveWorkPlaneZ());
		Properties->FloorMaterial = ParentMode->SavedFloorMaterial;
		Properties->bEnableGridSnap = ParentMode->SavedFloorGridSnap;
		Properties->GridSize = ParentMode->SavedFloorGridSize;
		Properties->bSnapToWallTops = ParentMode->SavedFloorSnapToWallTops;
		Properties->SnapAnchorThreshold = ParentMode->SavedFloorSnapThreshold;
	}

	// 注册点击拖拽行为
	UClickDragInputBehavior* ClickDragBehavior = NewObject<UClickDragInputBehavior>();
	ClickDragBehavior->Initialize(this);
	AddInputBehavior(ClickDragBehavior);

	// 注册悬停行为用于预览和锚点高亮
	ULocalMouseHoverBehavior* HoverBehavior = NewObject<ULocalMouseHoverBehavior>();
	HoverBehavior->Initialize();
	HoverBehavior->BeginHitTestFunc = [this](const FInputDeviceRay& PressPos) -> FInputRayHit
	{
		FVector HitPos;
		return FindRayHit(PressPos.WorldRay, HitPos);
	};
	HoverBehavior->OnUpdateHoverFunc = [this](const FInputDeviceRay& DevicePos) -> bool
	{
		FVector HitPos;
		FInputRayHit Hit = FindRayHit(DevicePos.WorldRay, HitPos);
		if (Hit.bHit)
		{
			FVector Snapped = SnapToGrid(HitPos);
			Snapped.Z = (float)Properties->FloorHeight;

			// 检查锚点吸附
			bHasHighlightedAnchor = false;
			if (Properties->bSnapToWallTops)
			{
				bool bSnapped = false;
				FVector AnchorPos = SnapToAnchor(Snapped, bSnapped);
				if (bSnapped)
				{
					HoverPoint = AnchorPos;
					bHasHighlightedAnchor = true;
					HighlightedAnchor = AnchorPos;
				}
				else
				{
					HoverPoint = Snapped;
				}
			}
			else
			{
				HoverPoint = Snapped;
			}
			bHasHoverPoint = true;
			UpdatePreview();
		}
		return true;
	};
	HoverBehavior->OnEndHoverFunc = [this]()
	{
		bHasHoverPoint = false;
		bHasHighlightedAnchor = false;
	};
	AddInputBehavior(HoverBehavior);
}

void UWorldCreationFloorTool::Shutdown(EToolShutdownType ShutdownType)
{
	if (PreviewFloorActor)
	{
		PreviewFloorActor->Destroy();
		PreviewFloorActor = nullptr;
	}
	UInteractiveTool::Shutdown(ShutdownType);
}

FInputRayHit UWorldCreationFloorTool::FindRayHit(const FRay& WorldRay, FVector& HitPos)
{
	const float PlaneZ = Properties ? static_cast<float>(Properties->FloorHeight) : (ParentMode ? ParentMode->GetActiveWorkPlaneZ() : 0.0f);
	const bool bLockWorkPlane = ParentMode ? ParentMode->bLockToWorkPlane : true;

	if (bLockWorkPlane)
	{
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

	FCollisionQueryParams Params(SCENE_QUERY_STAT(FloorToolTrace), true);
	if (PreviewFloorActor)
	{
		Params.AddIgnoredActor(PreviewFloorActor);
	}
	FHitResult HitResult;
	bool bHit = TargetWorld->LineTraceSingleByChannel(HitResult, WorldRay.Origin, WorldRay.Origin + WorldRay.Direction * 100000.0f, ECC_Visibility, Params);
	if (bHit)
	{
		HitPos = HitResult.ImpactPoint;
		return FInputRayHit(HitResult.Distance);
	}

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

FVector UWorldCreationFloorTool::SnapToGrid(const FVector& Pos) const
{
	if (!Properties->bEnableGridSnap || Properties->GridSize <= 0)
		return Pos;

	float Grid = (float)Properties->GridSize;
	return FVector(
		FMath::RoundToFloat(Pos.X / Grid) * Grid,
		FMath::RoundToFloat(Pos.Y / Grid) * Grid,
		Pos.Z
	);
}

void UWorldCreationFloorTool::RefreshAnchorsFromWorld()
{
	WallTopAnchors.Empty();
	if (!TargetWorld || !TargetWorld->PersistentLevel) return;

	for (AActor* Actor : TargetWorld->PersistentLevel->Actors)
	{
		if (!Actor || !IsValid(Actor) || Actor->HasAnyFlags(RF_Transient) || Actor->IsTemporarilyHiddenInEditor()) continue;
		if (AWorldCreationWallActor* W = Cast<AWorldCreationWallActor>(Actor))
		{
			const FWallParameters& P = W->GetWallParameters();
			// 只收集墙顶端点（用于楼板吸附）
			FVector TopStart(P.StartPoint.X, P.StartPoint.Y, P.StartPoint.Z + P.Height);
			FVector TopEnd(P.EndPoint.X, P.EndPoint.Y, P.EndPoint.Z + P.Height);
			WallTopAnchors.AddUnique(TopStart);
			WallTopAnchors.AddUnique(TopEnd);
		}
	}
}

FVector UWorldCreationFloorTool::SnapToAnchor(const FVector& RawPos, bool& bOutSnapped) const
{
	bOutSnapped = false;
	float BestDist = (float)Properties->SnapAnchorThreshold;
	FVector Best = RawPos;

	for (const FVector& AP : WallTopAnchors)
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

// IClickDragBehaviorTarget
FInputRayHit UWorldCreationFloorTool::CanBeginClickDragSequence(const FInputDeviceRay& PressPos)
{
	FVector HitPos;
	return FindRayHit(PressPos.WorldRay, HitPos);
}

void UWorldCreationFloorTool::OnClickPress(const FInputDeviceRay& PressPos)
{
	FVector HitPos;
	FInputRayHit Hit = FindRayHit(PressPos.WorldRay, HitPos);
	if (!Hit.bHit) return;

	FVector SnappedPos = SnapToGrid(HitPos);
	SnappedPos.Z = (float)Properties->FloorHeight;

	// 锚点吸附优先
	if (Properties->bSnapToWallTops)
	{
		RefreshAnchorsFromWorld();
		bool bSnapped = false;
		FVector AnchorPos = SnapToAnchor(SnappedPos, bSnapped);
		if (bSnapped)
		{
			SnappedPos = AnchorPos;
			// 吸附到锚点时，自动更新楼板高度为锚点高度
			Properties->FloorHeight = FMath::RoundToFloat(AnchorPos.Z);
		}
	}

	if (CurrentVertices.Num() >= 3 && IsNearFirstVertex(SnappedPos))
	{
		ClosePolygon();
		return;
	}

	CurrentVertices.Add(SnappedPos);
	bIsDrawing = true;
	UpdatePreview();
	UpdateStatusText();
}

void UWorldCreationFloorTool::OnClickDrag(const FInputDeviceRay& DragPos)
{
	// 悬停行为已处理预览更新
}

void UWorldCreationFloorTool::OnClickRelease(const FInputDeviceRay& ReleasePos)
{
	bHasHoverPoint = false;
	bHasHighlightedAnchor = false;
}

void UWorldCreationFloorTool::UpdatePreview()
{
	// 开洞模式下仅显示品红色线框，不生成实体楼板预览
	if (Properties && Properties->bCutHoleMode)
	{
		if (PreviewFloorActor)
		{
			PreviewFloorActor->Destroy();
			PreviewFloorActor = nullptr;
		}
		return;
	}

	if (CurrentVertices.Num() < 2)
	{
		if (PreviewFloorActor)
		{
			PreviewFloorActor->Destroy();
			PreviewFloorActor = nullptr;
		}
		return;
	}

	if (!PreviewFloorActor)
	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		FActorSpawnParameters SpawnParams;
		SpawnParams.bAllowDuringConstructionScript = true;
		SpawnParams.ObjectFlags = RF_Transient;
		PreviewFloorActor = TargetWorld->SpawnActor<AWorldCreationFloorActor>(AWorldCreationFloorActor::StaticClass(), FTransform::Identity, SpawnParams);
		if (PreviewFloorActor)
		{
			PreviewFloorActor->SetCreateCollision(false);
			PreviewFloorActor->SetActorLabel(TEXT("PreviewFloor"));
		}
	}

	FFloorParameters FloorParams;
	FloorParams.Thickness = (float)Properties->FloorThickness;
	FloorParams.Height = (float)Properties->FloorHeight;
	FloorParams.FloorMaterial = Properties->FloorMaterial;

	TArray<FVector> PreviewVerts = CurrentVertices;
	if (bHasHoverPoint && CurrentVertices.Num() >= 2)
		PreviewVerts.Add(HoverPoint);
	PreviewFloorActor->SetFloorGeometry(FloorParams, PreviewVerts);
}

void UWorldCreationFloorTool::UpdateStatusText()
{
	Properties->VertexCount = CurrentVertices.Num();
	if (CurrentVertices.Num() == 0)
		Properties->StatusText = TEXT("点击放置第一个顶点");
	else if (CurrentVertices.Num() == 1)
		Properties->StatusText = TEXT("点击放置第二个顶点");
	else if (CurrentVertices.Num() == 2)
		Properties->StatusText = TEXT("继续点击添加顶点，或点击首点附近闭合");
	else
		Properties->StatusText = FString::Printf(TEXT("已放置 %d 个顶点 — 点击首点附近闭合"), CurrentVertices.Num());
}

bool UWorldCreationFloorTool::IsNearFirstVertex(const FVector& TestPoint) const
{
	if (CurrentVertices.Num() < 3) return false;
	return FVector::Dist2D(TestPoint, CurrentVertices[0]) < 20.0f;
}

void UWorldCreationFloorTool::ClosePolygon()
{
	if (CurrentVertices.Num() < 3) return;

	if (Properties && Properties->bCutHoleMode)
	{
		// 查找包含当前绘制洞口质心的目标楼板并挖洞
		FVector HoleCenter = FVector::ZeroVector;
		for (const FVector& V : CurrentVertices) HoleCenter += V;
		HoleCenter /= static_cast<float>(CurrentVertices.Num());

		AWorldCreationFloorActor* TargetFloor = nullptr;
		float BestZDiff = BIG_NUMBER;
		const float DesiredZ = static_cast<float>(Properties->FloorHeight);

		if (TargetWorld)
		{
			for (TActorIterator<AWorldCreationFloorActor> It(TargetWorld); It; ++It)
			{
				AWorldCreationFloorActor* Candidate = *It;
				if (!Candidate || !IsValid(Candidate) || Candidate->HasAnyFlags(RF_Transient) || Candidate->IsTemporarilyHiddenInEditor()) continue;
				if (Candidate->ContainsPoint2D(FVector2D(HoleCenter.X, HoleCenter.Y)))
				{
					const float ZDiff = FMath::Abs(Candidate->GetFloorParameters().Height - DesiredZ);
					if (ZDiff < BestZDiff)
					{
						BestZDiff = ZDiff;
						TargetFloor = Candidate;
					}
				}
			}
		}

		if (TargetFloor)
		{
			FScopedTransaction Transaction(LOCTEXT("CutFloorHoleTx", "在楼板中挖出多边形洞口"));
			TargetFloor->Modify();
			TargetFloor->AddHole(CurrentVertices);
			Properties->StatusText = FString::Printf(TEXT("已在楼板 %s 中成功开洞（共 %d 个洞口）"), *TargetFloor->GetActorLabel(), TargetFloor->GetHoles().Num());
		}
		else
		{
			Properties->StatusText = TEXT("未找到该区域下方的楼板，无法开洞");
		}
	}
	else
	{
		SpawnFloorActor();
	}

	CurrentVertices.Empty();
	bIsDrawing = false;
	if (PreviewFloorActor)
	{
		PreviewFloorActor->Destroy();
		PreviewFloorActor = nullptr;
	}
	if (!Properties || !Properties->bCutHoleMode)
	{
		UpdateStatusText();
	}
	else
	{
		Properties->VertexCount = 0;
	}
}

void UWorldCreationFloorTool::SpawnFloorActor()
{
	if (CurrentVertices.Num() < 3 || !TargetWorld) return;

	FScopedTransaction Transaction(LOCTEXT("SpawnFloorTransaction", "绘制楼板"));

	// 将楼板 Actor 原点放在多边形质心，便于 Gizmo 与烘焙居中
	FVector Centroid = FVector::ZeroVector;
	for (const FVector& V : CurrentVertices)
	{
		Centroid += V;
	}
	Centroid /= static_cast<float>(CurrentVertices.Num());
	Centroid.Z = static_cast<float>(Properties->FloorHeight);

	FFloorParameters FloorParams;
	FloorParams.Thickness = static_cast<float>(Properties->FloorThickness);
	FloorParams.Height = static_cast<float>(Properties->FloorHeight);
	FloorParams.FloorMaterial = Properties->FloorMaterial;
	FloorParams.FloorLevel = ParentMode ? ParentMode->ActiveFloorLevel : 0;

	FActorSpawnParameters SpawnParams;
	SpawnParams.bAllowDuringConstructionScript = true;
	SpawnParams.ObjectFlags = RF_Transactional;

	AWorldCreationFloorActor* FloorActor = nullptr;
	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		FloorActor = TargetWorld->SpawnActor<AWorldCreationFloorActor>(
			AWorldCreationFloorActor::StaticClass(), FTransform(Centroid), SpawnParams);
		if (FloorActor)
		{
			FloorActor->Modify();
			FloorActor->SetFloorGeometry(FloorParams, CurrentVertices);
			FloorActor->SetActorLabel(FString::Printf(TEXT("Floor_%d"), SpawnedFloors.Num()));
		}
	}
	if (FloorActor)
	{
		UWorldCreationEditorMode::RebuildBuildActorMesh(FloorActor);
		if (ParentMode) ParentMode->AssignWorldCreationFolder(FloorActor);
		SpawnedFloors.Add(FloorActor);
	}
}

void UWorldCreationFloorTool::FinishDrawing()
{
	if (CurrentVertices.Num() >= 3)
		ClosePolygon();
	else
	{
		CurrentVertices.Empty();
		bIsDrawing = false;
		if (PreviewFloorActor)
		{
			PreviewFloorActor->Destroy();
			PreviewFloorActor = nullptr;
		}
		UpdateStatusText();
	}
}

void UWorldCreationFloorTool::SyncHeightFromWorkPlane()
{
	if (ParentMode && Properties)
	{
		Properties->FloorHeight = FMath::RoundToInt(ParentMode->GetActiveWorkPlaneZ());
		UpdatePreview();
	}
}

void UWorldCreationFloorTool::TriggerClosePolygon()
{
	if (CurrentVertices.Num() >= 3)
	{
		ClosePolygon();
	}
}

void UWorldCreationFloorTool::RemoveLastVertex()
{
	if (CurrentVertices.Num() > 0)
	{
		CurrentVertices.Pop();
		bIsDrawing = CurrentVertices.Num() > 0;
		UpdatePreview();
		UpdateStatusText();
	}
}

void UWorldCreationFloorTool::CancelDrawing()
{
	CurrentVertices.Empty();
	bIsDrawing = false;
	if (PreviewFloorActor)
	{
		PreviewFloorActor->Destroy();
		PreviewFloorActor = nullptr;
	}
	UpdateStatusText();
}

void UWorldCreationFloorTool::ToggleCutHoleMode()
{
	if (!Properties) return;
	Properties->bCutHoleMode = !Properties->bCutHoleMode;
	CancelDrawing();
	Properties->StatusText = Properties->bCutHoleMode
		? TEXT("楼板开洞模式：在目标楼板区域依次点击定义洞口顶点，按 Enter 挖洞")
		: TEXT("楼板绘制模式：点击放置顶点，按 Enter 闭合生成楼板");
}

void UWorldCreationFloorTool::GenerateSlabsFromClosedWalls(bool bIsCeiling)
{
	if (!TargetWorld) return;

	const int32 FloorLvl = ParentMode ? ParentMode->ActiveFloorLevel : 0;
	const float WorkZ = ParentMode ? ParentMode->GetActiveWorkPlaneZ() : 0.0f;
	const float Thickness = Properties ? static_cast<float>(Properties->FloorThickness) : 20.0f;
	UMaterialInterface* Mat = Properties ? Properties->FloorMaterial : nullptr;

	FString StatusMsg;
	FWorldCreationArchitectureSolver::GenerateSlabsFromClosedWalls(
		TargetWorld, FloorLvl, WorkZ, Thickness, Mat, bIsCeiling, nullptr, &StatusMsg);

	if (Properties && !StatusMsg.IsEmpty())
	{
		Properties->StatusText = StatusMsg;
	}
}

bool UWorldCreationFloorTool::IsCutHoleMode() const
{
	return Properties && Properties->bCutHoleMode;
}

void UWorldCreationFloorTool::OnPropertyModified(UObject* PropertySet, FProperty* Property)
{
	// 将参数保存到持久化
	if (ParentMode)
	{
		ParentMode->SavedFloorThickness = Properties->FloorThickness;
		ParentMode->SavedFloorHeight = Properties->FloorHeight;
		ParentMode->SavedFloorMaterial = Properties->FloorMaterial;
		ParentMode->SavedFloorGridSnap = Properties->bEnableGridSnap;
		ParentMode->SavedFloorGridSize = Properties->GridSize;
		ParentMode->SavedFloorSnapToWallTops = Properties->bSnapToWallTops;
		ParentMode->SavedFloorSnapThreshold = Properties->SnapAnchorThreshold;
	}

	UpdatePreview();
}

// ===== Render =====

void UWorldCreationFloorTool::Render(IToolsContextRenderAPI* RenderAPI)
{
	if (ParentMode)
	{
		ParentMode->RenderWorkPlaneGrid(RenderAPI);
	}
	FPrimitiveDrawInterface* PDI = RenderAPI->GetPrimitiveDrawInterface();

	// 绘制墙顶锚点
	if (Properties->bSnapToWallTops)
	{
		RefreshAnchorsFromWorld();
		for (const FVector& AP : WallTopAnchors)
		{
			PDI->DrawPoint(AP, FColor::Cyan, 8.0f, SDPG_Foreground);
		}
	}

	// 高亮吸附的锚点
	if (bHasHighlightedAnchor)
	{
		PDI->DrawPoint(HighlightedAnchor, FColor::Magenta, 15.0f, SDPG_Foreground);
	}

	// 绘制已放置的顶点连线（开洞模式用醒目品红色区分）
	const FColor EdgeColor = (Properties && Properties->bCutHoleMode) ? FColor::Magenta : FColor::Yellow;
	for (int32 i = 0; i < CurrentVertices.Num() - 1; i++)
		DrawLine(PDI, CurrentVertices[i], CurrentVertices[i + 1], EdgeColor);

	// 鼠标到最后顶点的预览线
	if (bHasHoverPoint && CurrentVertices.Num() > 0)
		DrawLine(PDI, CurrentVertices.Last(), HoverPoint, FColor::Green);

	// 闭合提示线
	if (CurrentVertices.Num() >= 3)
	{
		DrawLine(PDI, CurrentVertices.Last(), CurrentVertices[0], FColor(255, 128, 0));
		PDI->DrawPoint(CurrentVertices[0], FColor::Red, 15.0f, SDPG_Foreground);
	}
}

void UWorldCreationFloorTool::DrawLine(FPrimitiveDrawInterface* PDI, const FVector& Start, const FVector& End, FColor Color) const
{
	PDI->DrawLine(Start, End, Color, SDPG_Foreground, 2.0f, 0.0f, true);
}

void UWorldCreationFloorTool::DrawHUD(FCanvas* Canvas, IToolsContextRenderAPI* RenderAPI)
{
	if (Canvas && CurrentVertices.Num() > 0)
	{
		FString Text = FString::Printf(TEXT("顶点数: %d"), CurrentVertices.Num());
		if (CurrentVertices.Num() >= 3)
			Text += TEXT("（点击红点附近闭合）");

		FCanvasTextItem TextItem(FVector2D(10, 100), FText::FromString(Text), GEngine->GetLargeFont(), FColor::White);
		TextItem.EnableShadow(FLinearColor::Black);
		Canvas->DrawItem(TextItem);
	}
}

#undef LOCTEXT_NAMESPACE
