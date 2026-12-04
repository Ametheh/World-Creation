// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationEditorMode.h"
#include "WorldCreationEditorModeToolkit.h"
#include "WorldCreationEditorModeCommands.h"
#include "WorldCreationStyle.h"

// UE 5.7+ moved this header to Tools/ subfolder
#include "Tools/EdModeInteractiveToolsContext.h"

#include "InteractiveToolManager.h"
#include "BaseGizmos/TransformGizmoUtil.h"
#include "ToolContextInterfaces.h"
#include "SceneManagement.h"
#include "EngineUtils.h"
#include "Modules/ModuleManager.h"

#include "WorldCreationWallActor.h"
#include "WorldCreationFloorActor.h"
#include "WorldCreationStairActor.h"
#include "WorldCreationRampActor.h"
#include "WorldCreationBlockActor.h"
#include "WorldCreationRailingActor.h"

#include "Tools/WorldCreationReferenceTool.h"
#include "Tools/WorldCreationSelectTool.h"
#include "Tools/WorldCreationWallTool.h"
#include "Tools/WorldCreationFloorTool.h"
#include "Tools/WorldCreationStairTool.h"
#include "Tools/WorldCreationRampTool.h"
#include "Tools/WorldCreationBlockTool.h"
#include "Tools/WorldCreationRailingTool.h"

#define LOCTEXT_NAMESPACE "WorldCreationEditorMode"

const FEditorModeID UWorldCreationEditorMode::EM_WorldCreationEditorModeId = TEXT("EM_WorldCreationEditorMode");

FString UWorldCreationEditorMode::SelectToolName = TEXT("WorldCreation_SelectTool");
FString UWorldCreationEditorMode::WallToolName = TEXT("WorldCreation_WallTool");
FString UWorldCreationEditorMode::FloorToolName = TEXT("WorldCreation_FloorTool");
FString UWorldCreationEditorMode::StairToolName = TEXT("WorldCreation_StairTool");
FString UWorldCreationEditorMode::RampToolName = TEXT("WorldCreation_RampTool");
FString UWorldCreationEditorMode::BlockToolName = TEXT("WorldCreation_BlockTool");
FString UWorldCreationEditorMode::RailingToolName = TEXT("WorldCreation_RailingTool");
FString UWorldCreationEditorMode::ReferenceToolName = TEXT("WorldCreation_ReferenceTool");

UWorldCreationEditorMode::UWorldCreationEditorMode()
{
	FModuleManager::Get().LoadModule("EditorStyle");

	Info = FEditorModeInfo(
		UWorldCreationEditorMode::EM_WorldCreationEditorModeId,
		LOCTEXT("ModeName", "World Creation"),
		FSlateIcon(FWorldCreationStyle::GetStyleSetName(), "WorldCreation.ModeIcon", "WorldCreation.ModeIcon.Small"),
		true);
}

UWorldCreationEditorMode::~UWorldCreationEditorMode()
{
}

void UWorldCreationEditorMode::ActorSelectionChangeNotify()
{
}

void UWorldCreationEditorMode::Enter()
{
	UEdMode::Enter();

	// 注册 Transform Gizmo 上下文对象，供 SelectTool 等工具创建 CombinedTransformGizmo。
	// 参考 ModelingToolsEditorMode：不在 Exit() 中注销，避免与其他共享 ToolsContext 的模式切换时相互破坏。
	if (UInteractiveToolsContext* ToolsContext = GetInteractiveToolsContext())
	{
		UE::TransformGizmoUtil::RegisterTransformGizmoContextObject(ToolsContext);
	}

	const FWorldCreationEditorModeCommands& Commands = FWorldCreationEditorModeCommands::Get();

	UWorldCreationSelectToolBuilder* SelectToolBuilder = NewObject<UWorldCreationSelectToolBuilder>(this);
	SelectToolBuilder->SetParentMode(this);
	RegisterTool(Commands.SelectTool, SelectToolName, SelectToolBuilder);

	UWorldCreationWallToolBuilder* WallToolBuilder = NewObject<UWorldCreationWallToolBuilder>(this);
	WallToolBuilder->SetParentMode(this);
	RegisterTool(Commands.WallTool, WallToolName, WallToolBuilder);

	UWorldCreationFloorToolBuilder* FloorToolBuilder = NewObject<UWorldCreationFloorToolBuilder>(this);
	FloorToolBuilder->SetParentMode(this);
	RegisterTool(Commands.FloorTool, FloorToolName, FloorToolBuilder);

	UWorldCreationStairToolBuilder* StairToolBuilder = NewObject<UWorldCreationStairToolBuilder>(this);
	StairToolBuilder->SetParentMode(this);
	RegisterTool(Commands.StairTool, StairToolName, StairToolBuilder);

	UWorldCreationRampToolBuilder* RampToolBuilder = NewObject<UWorldCreationRampToolBuilder>(this);
	RampToolBuilder->SetParentMode(this);
	RegisterTool(Commands.RampTool, RampToolName, RampToolBuilder);

	UWorldCreationBlockToolBuilder* BlockToolBuilder = NewObject<UWorldCreationBlockToolBuilder>(this);
	BlockToolBuilder->SetParentMode(this);
	RegisterTool(Commands.BlockTool, BlockToolName, BlockToolBuilder);

	UWorldCreationRailingToolBuilder* RailingToolBuilder = NewObject<UWorldCreationRailingToolBuilder>(this);
	RailingToolBuilder->SetParentMode(this);
	RegisterTool(Commands.RailingTool, RailingToolName, RailingToolBuilder);

	UWorldCreationReferenceToolBuilder* RefToolBuilder = NewObject<UWorldCreationReferenceToolBuilder>(this);
	RefToolBuilder->SetParentMode(this);
	RegisterTool(Commands.ReferenceTool, ReferenceToolName, RefToolBuilder);

	GetToolManager()->SelectActiveToolType(EToolSide::Left, SelectToolName);
	ApplyFloorVisibilityFilter();
}

void UWorldCreationEditorMode::Exit()
{
	RestoreAllActorVisibility();
	UEdMode::Exit();
}

void UWorldCreationEditorMode::CreateToolkit()
{
	Toolkit = MakeShareable(new FWorldCreationEditorModeToolkit);
}

void UWorldCreationEditorMode::BindCommands()
{
	UEdMode::BindCommands();

	if (!Toolkit.IsValid())
	{
		return;
	}

	const FWorldCreationEditorModeCommands& Commands = FWorldCreationEditorModeCommands::Get();
	const TSharedRef<FUICommandList>& CommandList = Toolkit->GetToolkitCommands();

	CommandList->MapAction(
		Commands.FloorLevelUp,
		FExecuteAction::CreateUObject(this, &UWorldCreationEditorMode::StepFloorLevel, 1));

	CommandList->MapAction(
		Commands.FloorLevelDown,
		FExecuteAction::CreateUObject(this, &UWorldCreationEditorMode::StepFloorLevel, -1));

	CommandList->MapAction(
		Commands.ConfirmAction,
		FExecuteAction::CreateUObject(this, &UWorldCreationEditorMode::HandleConfirmAction));

	CommandList->MapAction(
		Commands.CancelAction,
		FExecuteAction::CreateUObject(this, &UWorldCreationEditorMode::HandleCancelAction));

	CommandList->MapAction(
		Commands.UndoLastStep,
		FExecuteAction::CreateUObject(this, &UWorldCreationEditorMode::HandleUndoLastStepAction));

	CommandList->MapAction(
		Commands.DeleteAction,
		FExecuteAction::CreateUObject(this, &UWorldCreationEditorMode::HandleDeleteAction));
}

EEditAction::Type UWorldCreationEditorMode::GetActionEditDelete()
{
	if (UInteractiveToolManager* ToolMgr = GetToolManager())
	{
		if (Cast<UWorldCreationSelectTool>(ToolMgr->GetActiveTool(EToolSide::Left)))
		{
			return EEditAction::Process;
		}
	}
	return EEditAction::Skip;
}

bool UWorldCreationEditorMode::ProcessEditDelete()
{
	if (UInteractiveToolManager* ToolMgr = GetToolManager())
	{
		if (UWorldCreationSelectTool* SelectTool = Cast<UWorldCreationSelectTool>(ToolMgr->GetActiveTool(EToolSide::Left)))
		{
			if (SelectTool->DeleteSelected())
			{
				return true;
			}
		}
	}
	return UEdMode::ProcessEditDelete();
}

TMap<FName, TArray<TSharedPtr<FUICommandInfo>>> UWorldCreationEditorMode::GetModeCommands() const
{
	return FWorldCreationEditorModeCommands::Get().GetCommands();
}

// ===== 多层工作平面与楼层管理 =====

FString UWorldCreationEditorMode::GetActiveFloorDisplayName() const
{
	if (ActiveFloorLevel >= 0)
	{
		return FString::Printf(TEXT("%dF"), ActiveFloorLevel + 1);
	}
	return FString::Printf(TEXT("B%d"), -ActiveFloorLevel);
}

void UWorldCreationEditorMode::SetActiveFloorLevel(int32 NewLevel)
{
	ActiveFloorLevel = FMath::Clamp(NewLevel, -10, 50);
	SavedFloorHeight = FMath::RoundToInt(GetActiveWorkPlaneZ());
	ApplyFloorVisibilityFilter();

	if (UInteractiveToolManager* ToolMgr = GetToolManager())
	{
		if (UWorldCreationFloorTool* FloorTool = Cast<UWorldCreationFloorTool>(ToolMgr->GetActiveTool(EToolSide::Left)))
		{
			FloorTool->SyncHeightFromWorkPlane();
		}
	}
}

void UWorldCreationEditorMode::StepFloorLevel(int32 Delta)
{
	SetActiveFloorLevel(ActiveFloorLevel + Delta);
}

void UWorldCreationEditorMode::SetStoryHeight(float NewHeight)
{
	StoryHeight = FMath::Clamp(NewHeight, 50.0f, 2000.0f);
	SavedFloorHeight = FMath::RoundToInt(GetActiveWorkPlaneZ());
	if (UInteractiveToolManager* ToolMgr = GetToolManager())
	{
		if (UWorldCreationFloorTool* FloorTool = Cast<UWorldCreationFloorTool>(ToolMgr->GetActiveTool(EToolSide::Left)))
		{
			FloorTool->SyncHeightFromWorkPlane();
		}
	}
}

void UWorldCreationEditorMode::SetIsolateActiveFloor(bool bIsolate)
{
	bIsolateActiveFloor = bIsolate;
	if (bIsolateActiveFloor)
	{
		bHideUpperFloors = false;
	}
	ApplyFloorVisibilityFilter();
}

void UWorldCreationEditorMode::SetHideUpperFloors(bool bHideUpper)
{
	bHideUpperFloors = bHideUpper;
	if (bHideUpperFloors)
	{
		bIsolateActiveFloor = false;
	}
	ApplyFloorVisibilityFilter();
}

int32 UWorldCreationEditorMode::GetActorFloorLevel(const AActor* Actor, bool& bOutIsBuildActor)
{
	bOutIsBuildActor = false;
	if (!Actor || !IsValid(Actor))
	{
		return 0;
	}

	if (const AWorldCreationWallActor* Wall = Cast<AWorldCreationWallActor>(Actor))
	{
		bOutIsBuildActor = true;
		return Wall->GetFloorLevel();
	}
	if (const AWorldCreationFloorActor* Floor = Cast<AWorldCreationFloorActor>(Actor))
	{
		bOutIsBuildActor = true;
		return Floor->GetFloorLevel();
	}
	if (const AWorldCreationStairActor* Stair = Cast<AWorldCreationStairActor>(Actor))
	{
		bOutIsBuildActor = true;
		return Stair->GetFloorLevel();
	}
	if (const AWorldCreationRampActor* Ramp = Cast<AWorldCreationRampActor>(Actor))
	{
		bOutIsBuildActor = true;
		return Ramp->GetFloorLevel();
	}
	if (const AWorldCreationBlockActor* Block = Cast<AWorldCreationBlockActor>(Actor))
	{
		bOutIsBuildActor = true;
		return Block->GetFloorLevel();
	}
	if (const AWorldCreationRailingActor* Railing = Cast<AWorldCreationRailingActor>(Actor))
	{
		bOutIsBuildActor = true;
		return Railing->GetFloorLevel();
	}
	return 0;
}

void UWorldCreationEditorMode::ApplyFloorVisibilityFilter()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!Actor || !IsValid(Actor) || Actor->HasAnyFlags(RF_Transient))
		{
			continue;
		}

		bool bIsBuildActor = false;
		const int32 ActorFloor = GetActorFloorLevel(Actor, bIsBuildActor);
		if (!bIsBuildActor)
		{
			continue;
		}

		bool bShouldHide = false;
		if (bIsolateActiveFloor)
		{
			bShouldHide = (ActorFloor != ActiveFloorLevel);
		}
		else if (bHideUpperFloors)
		{
			bShouldHide = (ActorFloor > ActiveFloorLevel);
		}

		if (Actor->IsTemporarilyHiddenInEditor() != bShouldHide)
		{
			Actor->SetIsTemporarilyHiddenInEditor(bShouldHide);
		}
	}
}

void UWorldCreationEditorMode::RestoreAllActorVisibility()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!Actor || !IsValid(Actor))
		{
			continue;
		}
		bool bIsBuildActor = false;
		GetActorFloorLevel(Actor, bIsBuildActor);
		if (bIsBuildActor && Actor->IsTemporarilyHiddenInEditor())
		{
			Actor->SetIsTemporarilyHiddenInEditor(false);
		}
	}
}

void UWorldCreationEditorMode::RenderWorkPlaneGrid(IToolsContextRenderAPI* RenderAPI) const
{
	if (!bShowWorkPlaneGrid || !RenderAPI)
	{
		return;
	}

	// 仅在非 0 高度或强制锁定工作平面时显示参考网格（1F Z=0 已有引擎默认地面网格）
	const float Z = GetActiveWorkPlaneZ();
	if (FMath::IsNearlyZero(Z, 0.5f))
	{
		return;
	}

	FPrimitiveDrawInterface* PDI = RenderAPI->GetPrimitiveDrawInterface();
	if (!PDI)
	{
		return;
	}

	const float HalfExtent = 2000.0f;
	const float Step = 200.0f;
	const FLinearColor GridColor(0.2f, 0.75f, 1.0f, 0.35f);
	const FLinearColor AxisColor(0.2f, 0.9f, 1.0f, 0.7f);

	for (float Offset = -HalfExtent; Offset <= HalfExtent + 0.1f; Offset += Step)
	{
		const bool bIsCenter = FMath::IsNearlyZero(Offset, 0.1f);
		const FLinearColor LineColor = bIsCenter ? AxisColor : GridColor;
		const float Thickness = bIsCenter ? 1.5f : 0.6f;

		PDI->DrawLine(FVector(-HalfExtent, Offset, Z), FVector(HalfExtent, Offset, Z), LineColor, SDPG_World, Thickness, 0.0f, true);
		PDI->DrawLine(FVector(Offset, -HalfExtent, Z), FVector(Offset, HalfExtent, Z), LineColor, SDPG_World, Thickness, 0.0f, true);
	}
}

// ===== 快捷键动作分发 =====

void UWorldCreationEditorMode::HandleConfirmAction()
{
	UInteractiveToolManager* ToolMgr = GetToolManager();
	if (!ToolMgr) return;

	UInteractiveTool* ActiveTool = ToolMgr->GetActiveTool(EToolSide::Left);
	if (UWorldCreationFloorTool* FloorTool = Cast<UWorldCreationFloorTool>(ActiveTool))
	{
		FloorTool->TriggerClosePolygon();
	}
	else if (UWorldCreationWallTool* WallTool = Cast<UWorldCreationWallTool>(ActiveTool))
	{
		WallTool->FinishCurrentChain();
	}
	else if (UWorldCreationRailingTool* RailingTool = Cast<UWorldCreationRailingTool>(ActiveTool))
	{
		RailingTool->FinishCurrentChain();
	}
}

void UWorldCreationEditorMode::HandleCancelAction()
{
	UInteractiveToolManager* ToolMgr = GetToolManager();
	if (!ToolMgr) return;

	UInteractiveTool* ActiveTool = ToolMgr->GetActiveTool(EToolSide::Left);
	if (UWorldCreationWallTool* WallTool = Cast<UWorldCreationWallTool>(ActiveTool))
	{
		WallTool->CancelDrawing();
	}
	else if (UWorldCreationFloorTool* FloorTool = Cast<UWorldCreationFloorTool>(ActiveTool))
	{
		FloorTool->CancelDrawing();
	}
	else if (UWorldCreationStairTool* StairTool = Cast<UWorldCreationStairTool>(ActiveTool))
	{
		StairTool->CancelDrawing();
	}
	else if (UWorldCreationRampTool* RampTool = Cast<UWorldCreationRampTool>(ActiveTool))
	{
		RampTool->CancelDrawing();
	}
	else if (UWorldCreationBlockTool* BlockTool = Cast<UWorldCreationBlockTool>(ActiveTool))
	{
		BlockTool->CancelDragging();
	}
	else if (UWorldCreationRailingTool* RailingTool = Cast<UWorldCreationRailingTool>(ActiveTool))
	{
		RailingTool->CancelDrawing();
	}
	else if (UWorldCreationSelectTool* SelectTool = Cast<UWorldCreationSelectTool>(ActiveTool))
	{
		SelectTool->ClearSelection();
	}
}

void UWorldCreationEditorMode::HandleUndoLastStepAction()
{
	UInteractiveToolManager* ToolMgr = GetToolManager();
	if (!ToolMgr) return;

	UInteractiveTool* ActiveTool = ToolMgr->GetActiveTool(EToolSide::Left);
	if (UWorldCreationFloorTool* FloorTool = Cast<UWorldCreationFloorTool>(ActiveTool))
	{
		FloorTool->RemoveLastVertex();
	}
	else if (UWorldCreationWallTool* WallTool = Cast<UWorldCreationWallTool>(ActiveTool))
	{
		WallTool->UndoLastWallSegment();
	}
	else if (UWorldCreationRailingTool* RailingTool = Cast<UWorldCreationRailingTool>(ActiveTool))
	{
		RailingTool->UndoLastSegment();
	}
	else if (UWorldCreationSelectTool* SelectTool = Cast<UWorldCreationSelectTool>(ActiveTool))
	{
		SelectTool->HandleBackspaceAction();
	}
}

void UWorldCreationEditorMode::HandleDeleteAction()
{
	UInteractiveToolManager* ToolMgr = GetToolManager();
	if (!ToolMgr) return;

	if (UWorldCreationSelectTool* SelectTool = Cast<UWorldCreationSelectTool>(ToolMgr->GetActiveTool(EToolSide::Left)))
	{
		SelectTool->DeleteSelected();
	}
}

#undef LOCTEXT_NAMESPACE
