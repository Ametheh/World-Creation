// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationEditorMode.h"
#include "WorldCreationEditorModeToolkit.h"
#include "WorldCreationEditorModeCommands.h"
#include "WorldCreationStyle.h"
#include "WorldCreationMaterialFactory.h"
#include "WorldCreationMeshBuilder.h"

// UE 5.7+ moved this header to Tools/ subfolder
#include "Tools/EdModeInteractiveToolsContext.h"

#include "InteractiveToolManager.h"
#include "BaseGizmos/TransformGizmoUtil.h"
#include "ToolContextInterfaces.h"
#include "SceneManagement.h"
#include "EngineUtils.h"
#include "Modules/ModuleManager.h"
#include "ScopedTransaction.h"

#include "WorldCreationWallActor.h"
#include "WorldCreationFloorActor.h"
#include "WorldCreationStairActor.h"
#include "WorldCreationRampActor.h"
#include "WorldCreationBlockActor.h"
#include "WorldCreationRailingActor.h"
#include "WorldCreationRoofActor.h"

#include "Tools/WorldCreationReferenceTool.h"
#include "Tools/WorldCreationSelectTool.h"
#include "Tools/WorldCreationWallTool.h"
#include "Tools/WorldCreationFloorTool.h"
#include "Tools/WorldCreationStairTool.h"
#include "Tools/WorldCreationRampTool.h"
#include "Tools/WorldCreationBlockTool.h"
#include "Tools/WorldCreationRailingTool.h"
#include "Tools/WorldCreationRoofTool.h"

#define LOCTEXT_NAMESPACE "WorldCreationEditorMode"

const FEditorModeID UWorldCreationEditorMode::EM_WorldCreationEditorModeId = TEXT("EM_WorldCreationEditorMode");

FString UWorldCreationEditorMode::SelectToolName = TEXT("WorldCreation_SelectTool");
FString UWorldCreationEditorMode::WallToolName = TEXT("WorldCreation_WallTool");
FString UWorldCreationEditorMode::FloorToolName = TEXT("WorldCreation_FloorTool");
FString UWorldCreationEditorMode::StairToolName = TEXT("WorldCreation_StairTool");
FString UWorldCreationEditorMode::RampToolName = TEXT("WorldCreation_RampTool");
FString UWorldCreationEditorMode::BlockToolName = TEXT("WorldCreation_BlockTool");
FString UWorldCreationEditorMode::RailingToolName = TEXT("WorldCreation_RailingTool");
FString UWorldCreationEditorMode::RoofToolName = TEXT("WorldCreation_RoofTool");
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

	LoadSettingsFromConfig();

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

	UWorldCreationRoofToolBuilder* RoofToolBuilder = NewObject<UWorldCreationRoofToolBuilder>(this);
	RoofToolBuilder->SetParentMode(this);
	RegisterTool(Commands.RoofTool, RoofToolName, RoofToolBuilder);

	UWorldCreationReferenceToolBuilder* RefToolBuilder = NewObject<UWorldCreationReferenceToolBuilder>(this);
	RefToolBuilder->SetParentMode(this);
	RegisterTool(Commands.ReferenceTool, ReferenceToolName, RefToolBuilder);

	GetToolManager()->SelectActiveToolType(EToolSide::Left, SelectToolName);
	ApplyFloorVisibilityFilter();
}

void UWorldCreationEditorMode::Exit()
{
	SaveSettingsToConfig();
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

	CommandList->MapAction(
		Commands.DuplicateAction,
		FExecuteAction::CreateUObject(this, &UWorldCreationEditorMode::HandleDuplicateAction));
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

FString UWorldCreationEditorMode::GetFloorDisplayName(int32 FloorLevel)
{
	if (FloorLevel >= 0)
	{
		return FString::Printf(TEXT("%dF"), FloorLevel + 1);
	}
	return FString::Printf(TEXT("B%d"), -FloorLevel);
}

FString UWorldCreationEditorMode::GetActiveFloorDisplayName() const
{
	return GetFloorDisplayName(ActiveFloorLevel);
}

void UWorldCreationEditorMode::SetActiveFloorLevel(int32 NewLevel)
{
	ActiveFloorLevel = FMath::Clamp(NewLevel, -10, 50);
	SavedFloorHeight = FMath::RoundToInt(GetActiveWorkPlaneZ());
	ApplyFloorVisibilityFilter();

	if (UInteractiveToolManager* ToolMgr = GetToolManager())
	{
		UInteractiveTool* ActiveTool = ToolMgr->GetActiveTool(EToolSide::Left);
		if (UWorldCreationFloorTool* FloorTool = Cast<UWorldCreationFloorTool>(ActiveTool))
		{
			FloorTool->SyncHeightFromWorkPlane();
		}
		else if (UWorldCreationRoofTool* RoofTool = Cast<UWorldCreationRoofTool>(ActiveTool))
		{
			RoofTool->SyncHeightFromWorkPlane();
		}
		else if (UWorldCreationReferenceTool* RefTool = Cast<UWorldCreationReferenceTool>(ActiveTool))
		{
			RefTool->SyncActiveFloorBinding();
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
	SaveSettingsToConfig();
	if (UInteractiveToolManager* ToolMgr = GetToolManager())
	{
		UInteractiveTool* ActiveTool = ToolMgr->GetActiveTool(EToolSide::Left);
		if (UWorldCreationFloorTool* FloorTool = Cast<UWorldCreationFloorTool>(ActiveTool))
		{
			FloorTool->SyncHeightFromWorkPlane();
		}
		else if (UWorldCreationRoofTool* RoofTool = Cast<UWorldCreationRoofTool>(ActiveTool))
		{
			RoofTool->SyncHeightFromWorkPlane();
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
	if (const AWorldCreationRoofActor* Roof = Cast<AWorldCreationRoofActor>(Actor))
	{
		bOutIsBuildActor = true;
		return Roof->GetFloorLevel();
	}
	return 0;
}

void UWorldCreationEditorMode::RebuildBuildActorMesh(AActor* Actor)
{
	if (!Actor || !IsValid(Actor)) return;
	if (AWorldCreationWallActor* Wall = Cast<AWorldCreationWallActor>(Actor)) Wall->RebuildMesh();
	else if (AWorldCreationFloorActor* Floor = Cast<AWorldCreationFloorActor>(Actor)) Floor->RebuildMesh();
	else if (AWorldCreationStairActor* Stair = Cast<AWorldCreationStairActor>(Actor)) Stair->RebuildMesh();
	else if (AWorldCreationRampActor* Ramp = Cast<AWorldCreationRampActor>(Actor)) Ramp->RebuildMesh();
	else if (AWorldCreationBlockActor* Block = Cast<AWorldCreationBlockActor>(Actor)) Block->RebuildMesh();
	else if (AWorldCreationRailingActor* Railing = Cast<AWorldCreationRailingActor>(Actor)) Railing->RebuildMesh();
	else if (AWorldCreationRoofActor* Roof = Cast<AWorldCreationRoofActor>(Actor)) Roof->RebuildMesh();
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
	else if (UWorldCreationRoofTool* RoofTool = Cast<UWorldCreationRoofTool>(ActiveTool))
	{
		RoofTool->TriggerClosePolygon();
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
	else if (UWorldCreationRoofTool* RoofTool = Cast<UWorldCreationRoofTool>(ActiveTool))
	{
		RoofTool->CancelDrawing();
	}
	else if (UWorldCreationReferenceTool* RefTool = Cast<UWorldCreationReferenceTool>(ActiveTool))
	{
		RefTool->CancelCalibration();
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
	else if (UWorldCreationRoofTool* RoofTool = Cast<UWorldCreationRoofTool>(ActiveTool))
	{
		RoofTool->RemoveLastVertex();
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

void UWorldCreationEditorMode::HandleDuplicateAction()
{
	UInteractiveToolManager* ToolMgr = GetToolManager();
	if (!ToolMgr) return;

	if (UWorldCreationSelectTool* SelectTool = Cast<UWorldCreationSelectTool>(ToolMgr->GetActiveTool(EToolSide::Left)))
	{
		SelectTool->DuplicateSelected(FVector(50.0f, 50.0f, 0.0f));
	}
}

// ===== Outliner 自动按楼层/类型归档 =====

FName UWorldCreationEditorMode::ComputeActorFolderPath(const AActor* Actor)
{
	bool bIsBuild = false;
	const int32 FloorLvl = GetActorFloorLevel(Actor, bIsBuild);
	if (!bIsBuild)
	{
		return NAME_None;
	}

	const FString FloorStr = GetFloorDisplayName(FloorLvl);
	FString CategoryStr = TEXT("Misc");
	if (Actor->IsA<AWorldCreationWallActor>()) CategoryStr = TEXT("Walls");
	else if (Actor->IsA<AWorldCreationFloorActor>()) CategoryStr = TEXT("Floors");
	else if (Actor->IsA<AWorldCreationStairActor>()) CategoryStr = TEXT("Stairs");
	else if (Actor->IsA<AWorldCreationRampActor>()) CategoryStr = TEXT("Ramps");
	else if (Actor->IsA<AWorldCreationBlockActor>()) CategoryStr = TEXT("Blocks");
	else if (Actor->IsA<AWorldCreationRailingActor>()) CategoryStr = TEXT("Railings");
	else if (Actor->IsA<AWorldCreationRoofActor>()) CategoryStr = TEXT("Roofs");

	return FName(*FString::Printf(TEXT("WorldCreation/%s/%s"), *FloorStr, *CategoryStr));
}

void UWorldCreationEditorMode::AssignWorldCreationFolder(AActor* Actor) const
{
	if (!bAutoOrganizeOutliner || !Actor || !IsValid(Actor) || Actor->HasAnyFlags(RF_Transient))
	{
		return;
	}
	const FName Folder = ComputeActorFolderPath(Actor);
	if (!Folder.IsNone())
	{
		Actor->SetFolderPath(Folder);
	}
}

int32 UWorldCreationEditorMode::OrganizeAllOutlinerFolders()
{
	UWorld* World = GetWorld();
	if (!World) return 0;

	FScopedTransaction Transaction(LOCTEXT("OrganizeOutlinerFoldersTx", "按楼层与类型整理 WorldCreation 目录"));
	int32 Count = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!Actor || !IsValid(Actor) || Actor->HasAnyFlags(RF_Transient)) continue;
		const FName Folder = ComputeActorFolderPath(Actor);
		if (!Folder.IsNone())
		{
			Actor->Modify();
			Actor->SetFolderPath(Folder);
			++Count;
		}
	}
	return Count;
}

// ===== 通用构件克隆与整层复制 =====

AActor* UWorldCreationEditorMode::CloneBuildActor(
	UWorld* World,
	AActor* SourceActor,
	const FVector& Offset,
	int32 TargetFloorLevel,
	const UWorldCreationEditorMode* Mode)
{
	if (!World || !SourceActor || !IsValid(SourceActor))
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParams.ObjectFlags = RF_Transactional;

	AActor* Cloned = nullptr;
	const FString BaseLabel = SourceActor->GetActorLabel();

	{
	const FWorldCreationRebuildSuppressor SuppressRebuild;

	if (const AWorldCreationWallActor* SrcWall = Cast<AWorldCreationWallActor>(SourceActor))
	{
		FWallParameters P = SrcWall->GetWallParameters();
		P.StartPoint += Offset;
		P.EndPoint += Offset;
		P.FloorLevel = TargetFloorLevel;
		if (AWorldCreationWallActor* NewWall = World->SpawnActor<AWorldCreationWallActor>(
			AWorldCreationWallActor::StaticClass(), FTransform((P.StartPoint + P.EndPoint) * 0.5f), SpawnParams))
		{
			NewWall->Modify();
			NewWall->SetWallParameters(P);
			for (const FWallOpening& Op : SrcWall->GetOpenings())
			{
				NewWall->AddOpening(Op);
			}
			NewWall->SetActorLabel(BaseLabel + TEXT("_Copy"));
			Cloned = NewWall;
		}
	}
	else if (const AWorldCreationFloorActor* SrcFloor = Cast<AWorldCreationFloorActor>(SourceActor))
	{
		FFloorParameters P = SrcFloor->GetFloorParameters();
		P.Height += Offset.Z;
		P.FloorLevel = TargetFloorLevel;

		TArray<FVector> NewVerts = SrcFloor->GetVertices();
		for (FVector& V : NewVerts) { V += Offset; }

		if (AWorldCreationFloorActor* NewFloor = World->SpawnActor<AWorldCreationFloorActor>(
			AWorldCreationFloorActor::StaticClass(), FTransform(SrcFloor->GetFloorCenter() + Offset), SpawnParams))
		{
			NewFloor->Modify();
			NewFloor->SetFloorParameters(P);
			NewFloor->SetVertices(NewVerts);
			for (const FFloorHole& Hole : SrcFloor->GetHoles())
			{
				TArray<FVector> HoleVerts = Hole.Vertices;
				for (FVector& HV : HoleVerts) { HV += Offset; }
				NewFloor->AddHole(HoleVerts);
			}
			NewFloor->SetActorLabel(BaseLabel + TEXT("_Copy"));
			Cloned = NewFloor;
		}
	}
	else if (const AWorldCreationStairActor* SrcStair = Cast<AWorldCreationStairActor>(SourceActor))
	{
		FStairParameters P = SrcStair->GetStairParameters();
		P.StartPoint += Offset;
		P.EndPoint += Offset;
		P.FloorLevel = TargetFloorLevel;
		if (AWorldCreationStairActor* NewStair = World->SpawnActor<AWorldCreationStairActor>(
			AWorldCreationStairActor::StaticClass(), FTransform((P.StartPoint + P.EndPoint) * 0.5f), SpawnParams))
		{
			NewStair->Modify();
			NewStair->SetStairParameters(P);
			NewStair->SetActorLabel(BaseLabel + TEXT("_Copy"));
			Cloned = NewStair;
		}
	}
	else if (const AWorldCreationRampActor* SrcRamp = Cast<AWorldCreationRampActor>(SourceActor))
	{
		FRampParameters P = SrcRamp->GetRampParameters();
		P.StartPoint += Offset;
		P.EndPoint += Offset;
		P.FloorLevel = TargetFloorLevel;
		if (AWorldCreationRampActor* NewRamp = World->SpawnActor<AWorldCreationRampActor>(
			AWorldCreationRampActor::StaticClass(), FTransform((P.StartPoint + P.EndPoint) * 0.5f), SpawnParams))
		{
			NewRamp->Modify();
			NewRamp->SetRampParameters(P);
			NewRamp->SetActorLabel(BaseLabel + TEXT("_Copy"));
			Cloned = NewRamp;
		}
	}
	else if (const AWorldCreationBlockActor* SrcBlock = Cast<AWorldCreationBlockActor>(SourceActor))
	{
		FBlockParameters P = SrcBlock->GetBlockParameters();
		P.Location += Offset;
		P.FloorLevel = TargetFloorLevel;
		if (AWorldCreationBlockActor* NewBlock = World->SpawnActor<AWorldCreationBlockActor>(
			AWorldCreationBlockActor::StaticClass(), FTransform(P.Location), SpawnParams))
		{
			NewBlock->Modify();
			NewBlock->SetBlockParameters(P);
			NewBlock->SetActorLabel(BaseLabel + TEXT("_Copy"));
			Cloned = NewBlock;
		}
	}
	else if (const AWorldCreationRailingActor* SrcRailing = Cast<AWorldCreationRailingActor>(SourceActor))
	{
		FRailingParameters P = SrcRailing->GetRailingParameters();
		P.StartPoint += Offset;
		P.EndPoint += Offset;
		P.FloorLevel = TargetFloorLevel;
		if (AWorldCreationRailingActor* NewRailing = World->SpawnActor<AWorldCreationRailingActor>(
			AWorldCreationRailingActor::StaticClass(), FTransform((P.StartPoint + P.EndPoint) * 0.5f), SpawnParams))
		{
			NewRailing->Modify();
			NewRailing->SetRailingParameters(P);
			NewRailing->SetActorLabel(BaseLabel + TEXT("_Copy"));
			Cloned = NewRailing;
		}
	}
	else if (const AWorldCreationRoofActor* SrcRoof = Cast<AWorldCreationRoofActor>(SourceActor))
	{
		FRoofParameters P = SrcRoof->GetRoofParameters();
		P.BaseZ += Offset.Z;
		P.FloorLevel = TargetFloorLevel;
		TArray<FVector> NewVerts = SrcRoof->GetBaseVertices();
		for (FVector& V : NewVerts) { V += Offset; }
		if (AWorldCreationRoofActor* NewRoof = World->SpawnActor<AWorldCreationRoofActor>(
			AWorldCreationRoofActor::StaticClass(), FTransform(SrcRoof->GetRoofCenter() + Offset), SpawnParams))
		{
			NewRoof->Modify();
			NewRoof->SetRoofParameters(P);
			NewRoof->SetBaseVertices(NewVerts);
			NewRoof->SetActorLabel(BaseLabel + TEXT("_Copy"));
			Cloned = NewRoof;
		}
	}
	}

	if (Cloned)
	{
		RebuildBuildActorMesh(Cloned);
		if (Mode)
		{
			Mode->AssignWorldCreationFolder(Cloned);
		}
	}
	return Cloned;
}

int32 UWorldCreationEditorMode::DuplicateActiveFloor(int32 FloorDelta, bool bSwitchToTargetFloor)
{
	UWorld* World = GetWorld();
	if (!World || FloorDelta == 0) return 0;

	const int32 SourceFloor = ActiveFloorLevel;
	const int32 TargetFloor = FMath::Clamp(ActiveFloorLevel + FloorDelta, -10, 50);
	if (TargetFloor == SourceFloor) return 0;

	TArray<AActor*> FloorActors;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!Actor || !IsValid(Actor) || Actor->HasAnyFlags(RF_Transient)) continue;
		bool bIsBuild = false;
		if (GetActorFloorLevel(Actor, bIsBuild) == SourceFloor && bIsBuild)
		{
			FloorActors.Add(Actor);
		}
	}
	if (FloorActors.Num() == 0)
	{
		return 0;
	}

	const FVector ZOffset(0.0f, 0.0f, static_cast<float>(TargetFloor - SourceFloor) * StoryHeight);
	FScopedTransaction Transaction(LOCTEXT("DuplicateFloorTransaction", "整层复制建筑构件"));

	TArray<AWorldCreationWallActor*> NewWalls;
	int32 ClonedCount = 0;
	for (AActor* Src : FloorActors)
	{
		if (AActor* Cloned = CloneBuildActor(World, Src, ZOffset, TargetFloor, this))
		{
			++ClonedCount;
			if (AWorldCreationWallActor* W = Cast<AWorldCreationWallActor>(Cloned))
			{
				NewWalls.Add(W);
			}
		}
	}

	if (NewWalls.Num() > 0)
	{
		AWorldCreationWallActor::UpdateWallsAndNeighborsBatch(NewWalls, World);
	}

	if (bSwitchToTargetFloor && ClonedCount > 0)
	{
		SetActiveFloorLevel(TargetFloor);
	}
	else
	{
		ApplyFloorVisibilityFilter();
	}

	return ClonedCount;
}

// ===== 配置持久化 =====

void UWorldCreationEditorMode::LoadSettingsFromConfig()
{
	const UWorldCreationEditorSettings* Settings = GetDefault<UWorldCreationEditorSettings>();
	if (!Settings) return;

	StoryHeight = FMath::Clamp(Settings->StoryHeight, 50.0f, 2000.0f);
	bLockToWorkPlane = Settings->bLockToWorkPlane;
	bShowWorkPlaneGrid = Settings->bShowWorkPlaneGrid;
	bAutoOrganizeOutliner = Settings->bAutoOrganizeOutliner;
	bAutoApplyWhiteboxPalette = Settings->bAutoApplyWhiteboxPalette;

	SavedWallDrawMode = Settings->WallDrawMode;
	SavedWallRectAutoFloor = Settings->bWallRectAutoFloor;
	SavedWallArcSegments = Settings->WallArcSegments;
	SavedWallHeight = Settings->WallHeight;
	SavedWallThickness = Settings->WallThickness;
	SavedCloseThreshold = Settings->WallCloseThreshold;
	SavedEnableAngleSnap = Settings->bWallAngleSnap;
	SavedSnapAngle = Settings->WallSnapAngle;
	SavedEnableLengthSnap = Settings->bWallLengthSnap;
	SavedSnapLength = Settings->WallSnapLength;
	SavedShowAnchors = Settings->bWallShowAnchors;

	SavedSelectShowAnchors = Settings->bSelectShowAnchors;
	SavedSelectEnableLengthSnap = Settings->bSelectLengthSnap;
	SavedSelectSnapLength = Settings->SelectSnapLength;
	SavedSelectOpeningWidth = Settings->OpeningWidth;
	SavedSelectOpeningHeight = Settings->OpeningHeight;
	SavedSelectOpeningZOffset = Settings->OpeningZOffset;
	SavedSelectOpeningShape = Settings->OpeningShape;
	SavedSelectOpeningArchSegments = Settings->OpeningArchSegments;
	SavedSelectOpeningGenerateFrame = Settings->bOpeningGenerateFrame;
	SavedSelectOpeningFrameThickness = Settings->OpeningFrameThickness;
	SavedSelectOpeningFrameDepthOffset = Settings->OpeningFrameDepthOffset;
	SavedSelectOpeningFillType = Settings->OpeningFillType;
	SavedSelectOpeningDoorOpenAngle = Settings->OpeningDoorOpenAngle;
	SavedSelectOpeningFlipDoorSwing = Settings->bOpeningFlipDoorSwing;
	SavedSelectOpeningFillHasCollision = Settings->bOpeningFillHasCollision;

	SavedFloorThickness = Settings->FloorThickness;
	SavedFloorGridSnap = Settings->bFloorGridSnap;
	SavedFloorGridSize = Settings->FloorGridSize;
	SavedFloorSnapToWallTops = Settings->bFloorSnapToWallTops;
	SavedFloorSnapThreshold = Settings->FloorSnapThreshold;

	SavedStairShape = Settings->StairShape;
	SavedStairStyle = Settings->StairStyle;
	SavedStairSlabThickness = Settings->StairSlabThickness;
	SavedStairTurnRight = Settings->bStairTurnRight;
	SavedStairLandingDepth = Settings->StairLandingDepth;
	SavedStairWellGap = Settings->StairWellGap;
	SavedStairInnerRadius = Settings->StairInnerRadius;
	SavedStairSweepAngle = Settings->StairSweepAngle;
	SavedStairClockwise = Settings->bStairClockwise;
	SavedStairWidth = Settings->StairWidth;
	SavedStairHeight = Settings->StairHeight;
	SavedStepCount = Settings->StairStepCount;
	SavedRampWidth = Settings->RampWidth;
	SavedRampStartHeight = Settings->RampStartHeight;
	SavedRampEndHeight = Settings->RampEndHeight;

	SavedBlockShape = Settings->BlockShape;
	SavedBlockAutoFitStoryHeight = Settings->bBlockAutoFitStoryHeight;
	SavedBlockWidth = Settings->BlockWidth;
	SavedBlockDepth = Settings->BlockDepth;
	SavedBlockHeight = Settings->BlockHeight;
	SavedBlockZOffset = Settings->BlockZOffset;
	SavedBlockCylinderSides = Settings->BlockCylinderSides;

	SavedRailingHeight = Settings->RailingHeight;
	SavedRailingPostSpacing = Settings->RailingPostSpacing;
	SavedRailingHandrailWidth = Settings->RailingHandrailWidth;
	SavedRailingPostSize = Settings->RailingPostSize;
	SavedRailingMiddleRail = Settings->bRailingMiddleRail;
	SavedRailingBottomRail = Settings->bRailingBottomRail;

	SavedRoofDrawMode = Settings->RoofDrawMode;
	SavedRoofType = Settings->RoofType;
	SavedRoofPitchAngle = Settings->RoofPitchAngle;
	SavedRoofOrientationYaw = Settings->RoofOrientationYaw;
	SavedRoofOverhang = Settings->RoofOverhang;
	SavedRoofThickness = Settings->RoofThickness;
	SavedRoofParapetHeight = Settings->RoofParapetHeight;
	SavedRoofParapetThickness = Settings->RoofParapetThickness;
	SavedRoofAutoFitWalls = Settings->bRoofAutoFitWalls;

	auto LoadMatPath = [](const FSoftObjectPath& Path) -> UMaterialInterface*
	{
		return Path.IsValid() ? Cast<UMaterialInterface>(Path.TryLoad()) : nullptr;
	};
	SavedWallMaterial = LoadMatPath(Settings->WallMaterialPath);
	SavedWallOuterMaterial = LoadMatPath(Settings->WallOuterMaterialPath);
	SavedWallInnerMaterial = LoadMatPath(Settings->WallInnerMaterialPath);
	SavedFloorMaterial = LoadMatPath(Settings->FloorMaterialPath);
	SavedStairMaterial = LoadMatPath(Settings->StairMaterialPath);
	SavedRampMaterial = LoadMatPath(Settings->RampMaterialPath);
	SavedBlockMaterial = LoadMatPath(Settings->BlockMaterialPath);
	SavedRailingMaterial = LoadMatPath(Settings->RailingMaterialPath);
	SavedRoofMaterial = LoadMatPath(Settings->RoofMaterialPath);
	SavedRoofFasciaMaterial = LoadMatPath(Settings->RoofFasciaMaterialPath);

	ReferenceFloorBindings = Settings->ReferenceFloorBindings;
}

void UWorldCreationEditorMode::SaveSettingsToConfig()
{
	UWorldCreationEditorSettings* Settings = GetMutableDefault<UWorldCreationEditorSettings>();
	if (!Settings) return;

	Settings->StoryHeight = StoryHeight;
	Settings->bLockToWorkPlane = bLockToWorkPlane;
	Settings->bShowWorkPlaneGrid = bShowWorkPlaneGrid;
	Settings->bAutoOrganizeOutliner = bAutoOrganizeOutliner;
	Settings->bAutoApplyWhiteboxPalette = bAutoApplyWhiteboxPalette;

	Settings->WallDrawMode = SavedWallDrawMode;
	Settings->bWallRectAutoFloor = SavedWallRectAutoFloor;
	Settings->WallArcSegments = SavedWallArcSegments;
	Settings->WallHeight = SavedWallHeight;
	Settings->WallThickness = SavedWallThickness;
	Settings->WallCloseThreshold = SavedCloseThreshold;
	Settings->bWallAngleSnap = SavedEnableAngleSnap;
	Settings->WallSnapAngle = SavedSnapAngle;
	Settings->bWallLengthSnap = SavedEnableLengthSnap;
	Settings->WallSnapLength = SavedSnapLength;
	Settings->bWallShowAnchors = SavedShowAnchors;

	Settings->bSelectShowAnchors = SavedSelectShowAnchors;
	Settings->bSelectLengthSnap = SavedSelectEnableLengthSnap;
	Settings->SelectSnapLength = SavedSelectSnapLength;
	Settings->OpeningWidth = SavedSelectOpeningWidth;
	Settings->OpeningHeight = SavedSelectOpeningHeight;
	Settings->OpeningZOffset = SavedSelectOpeningZOffset;
	Settings->OpeningShape = SavedSelectOpeningShape;
	Settings->OpeningArchSegments = SavedSelectOpeningArchSegments;
	Settings->bOpeningGenerateFrame = SavedSelectOpeningGenerateFrame;
	Settings->OpeningFrameThickness = SavedSelectOpeningFrameThickness;
	Settings->OpeningFrameDepthOffset = SavedSelectOpeningFrameDepthOffset;
	Settings->OpeningFillType = SavedSelectOpeningFillType;
	Settings->OpeningDoorOpenAngle = SavedSelectOpeningDoorOpenAngle;
	Settings->bOpeningFlipDoorSwing = SavedSelectOpeningFlipDoorSwing;
	Settings->bOpeningFillHasCollision = SavedSelectOpeningFillHasCollision;

	Settings->FloorThickness = SavedFloorThickness;
	Settings->bFloorGridSnap = SavedFloorGridSnap;
	Settings->FloorGridSize = SavedFloorGridSize;
	Settings->bFloorSnapToWallTops = SavedFloorSnapToWallTops;
	Settings->FloorSnapThreshold = SavedFloorSnapThreshold;

	Settings->StairShape = SavedStairShape;
	Settings->StairStyle = SavedStairStyle;
	Settings->StairSlabThickness = SavedStairSlabThickness;
	Settings->bStairTurnRight = SavedStairTurnRight;
	Settings->StairLandingDepth = SavedStairLandingDepth;
	Settings->StairWellGap = SavedStairWellGap;
	Settings->StairInnerRadius = SavedStairInnerRadius;
	Settings->StairSweepAngle = SavedStairSweepAngle;
	Settings->bStairClockwise = SavedStairClockwise;
	Settings->StairWidth = SavedStairWidth;
	Settings->StairHeight = SavedStairHeight;
	Settings->StairStepCount = SavedStepCount;
	Settings->RampWidth = SavedRampWidth;
	Settings->RampStartHeight = SavedRampStartHeight;
	Settings->RampEndHeight = SavedRampEndHeight;

	Settings->BlockShape = SavedBlockShape;
	Settings->bBlockAutoFitStoryHeight = SavedBlockAutoFitStoryHeight;
	Settings->BlockWidth = SavedBlockWidth;
	Settings->BlockDepth = SavedBlockDepth;
	Settings->BlockHeight = SavedBlockHeight;
	Settings->BlockZOffset = SavedBlockZOffset;
	Settings->BlockCylinderSides = SavedBlockCylinderSides;

	Settings->RailingHeight = SavedRailingHeight;
	Settings->RailingPostSpacing = SavedRailingPostSpacing;
	Settings->RailingHandrailWidth = SavedRailingHandrailWidth;
	Settings->RailingPostSize = SavedRailingPostSize;
	Settings->bRailingMiddleRail = SavedRailingMiddleRail;
	Settings->bRailingBottomRail = SavedRailingBottomRail;

	Settings->RoofDrawMode = SavedRoofDrawMode;
	Settings->RoofType = SavedRoofType;
	Settings->RoofPitchAngle = SavedRoofPitchAngle;
	Settings->RoofOrientationYaw = SavedRoofOrientationYaw;
	Settings->RoofOverhang = SavedRoofOverhang;
	Settings->RoofThickness = SavedRoofThickness;
	Settings->RoofParapetHeight = SavedRoofParapetHeight;
	Settings->RoofParapetThickness = SavedRoofParapetThickness;
	Settings->bRoofAutoFitWalls = SavedRoofAutoFitWalls;

	Settings->WallMaterialPath = FSoftObjectPath(SavedWallMaterial.Get());
	Settings->WallOuterMaterialPath = FSoftObjectPath(SavedWallOuterMaterial.Get());
	Settings->WallInnerMaterialPath = FSoftObjectPath(SavedWallInnerMaterial.Get());
	Settings->FloorMaterialPath = FSoftObjectPath(SavedFloorMaterial.Get());
	Settings->StairMaterialPath = FSoftObjectPath(SavedStairMaterial.Get());
	Settings->RampMaterialPath = FSoftObjectPath(SavedRampMaterial.Get());
	Settings->BlockMaterialPath = FSoftObjectPath(SavedBlockMaterial.Get());
	Settings->RailingMaterialPath = FSoftObjectPath(SavedRailingMaterial.Get());
	Settings->RoofMaterialPath = FSoftObjectPath(SavedRoofMaterial.Get());
	Settings->RoofFasciaMaterialPath = FSoftObjectPath(SavedRoofFasciaMaterial.Get());

	Settings->ReferenceFloorBindings = ReferenceFloorBindings;
	Settings->SaveConfig();
}

bool UWorldCreationEditorMode::GenerateAndApplyWhiteboxMaterialPalette(bool bApplyToExistingLevel, FString* OutStatusMsg)
{
	FWorldCreationMaterialPalette Palette;
	if (!FWorldCreationMaterialFactory::EnsureWhiteboxPalette(Palette, OutStatusMsg))
	{
		return false;
	}

	bAutoApplyWhiteboxPalette = true;
	SavedWallMaterial = Palette.Wall;
	SavedWallOuterMaterial = Palette.WallOuter;
	SavedWallInnerMaterial = Palette.Wall;
	SavedFloorMaterial = Palette.Floor;
	SavedStairMaterial = Palette.StairRamp;
	SavedRampMaterial = Palette.StairRamp;
	SavedBlockMaterial = Palette.CoverBlock;
	SavedRailingMaterial = Palette.Railing;
	SavedRoofMaterial = Palette.WallOuter;
	SavedRoofFasciaMaterial = Palette.Frame;
	SaveSettingsToConfig();

	if (bApplyToExistingLevel && GetWorld())
	{
		FScopedTransaction Transaction(LOCTEXT("ApplyWhiteboxPaletteTx", "为关卡构件应用白盒刻度材质"));
		int32 Updated = 0;
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			AActor* Act = *It;
			if (!Act || !IsValid(Act) || Act->HasAnyFlags(RF_Transient)) continue;

			if (AWorldCreationWallActor* W = Cast<AWorldCreationWallActor>(Act))
			{
				FWallParameters P = W->GetWallParameters();
				W->Modify();
				P.WallMaterial = Palette.Wall;
				P.OuterMaterial = Palette.WallOuter;
				P.InnerMaterial = Palette.Wall;
				P.FrameMaterial = Palette.Frame;
				P.LeafMaterial = Palette.Glass;
				W->SetWallParameters(P);
				++Updated;
			}
			else if (AWorldCreationFloorActor* F = Cast<AWorldCreationFloorActor>(Act))
			{
				FFloorParameters P = F->GetFloorParameters();
				F->Modify();
				P.FloorMaterial = Palette.Floor;
				F->SetFloorParameters(P);
				++Updated;
			}
			else if (AWorldCreationStairActor* S = Cast<AWorldCreationStairActor>(Act))
			{
				FStairParameters P = S->GetStairParameters();
				S->Modify();
				P.StairMaterial = Palette.StairRamp;
				S->SetStairParameters(P);
				++Updated;
			}
			else if (AWorldCreationRampActor* R = Cast<AWorldCreationRampActor>(Act))
			{
				FRampParameters P = R->GetRampParameters();
				R->Modify();
				P.RampMaterial = Palette.StairRamp;
				R->SetRampParameters(P);
				++Updated;
			}
			else if (AWorldCreationBlockActor* B = Cast<AWorldCreationBlockActor>(Act))
			{
				FBlockParameters P = B->GetBlockParameters();
				B->Modify();
				P.BlockMaterial = Palette.CoverBlock;
				B->SetBlockParameters(P);
				++Updated;
			}
			else if (AWorldCreationRailingActor* Rl = Cast<AWorldCreationRailingActor>(Act))
			{
				FRailingParameters P = Rl->GetRailingParameters();
				Rl->Modify();
				P.RailingMaterial = Palette.Railing;
				Rl->SetRailingParameters(P);
				++Updated;
			}
			else if (AWorldCreationRoofActor* Rf = Cast<AWorldCreationRoofActor>(Act))
			{
				FRoofParameters P = Rf->GetRoofParameters();
				Rf->Modify();
				P.RoofMaterial = Palette.WallOuter;
				P.FasciaMaterial = Palette.Frame;
				Rf->SetRoofParameters(P);
				++Updated;
			}
		}
		if (OutStatusMsg)
		{
			*OutStatusMsg = FString::Printf(TEXT("已生成白盒刻度材质包并同步套用到关卡中 %d 个构件"), Updated);
		}
	}
	return true;
}

#undef LOCTEXT_NAMESPACE
