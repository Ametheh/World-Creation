// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationEditorMode.h"
#include "WorldCreationEditorModeToolkit.h"

// UE 5.7+ moved this header to Tools/ subfolder
#include "Tools/EdModeInteractiveToolsContext.h"

#include "InteractiveToolManager.h"
#include "WorldCreationEditorModeCommands.h"
#include "Modules/ModuleManager.h"

#include "Tools/WorldCreationReferenceTool.h"
#include "Tools/WorldCreationSelectTool.h"
#include "Tools/WorldCreationWallTool.h"
#include "Tools/WorldCreationFloorTool.h"
#include "Tools/WorldCreationStairTool.h"
#include "Tools/WorldCreationRampTool.h"

#define LOCTEXT_NAMESPACE "WorldCreationEditorMode"

const FEditorModeID UWorldCreationEditorMode::EM_WorldCreationEditorModeId = TEXT("EM_WorldCreationEditorMode");

// 工具名称常量
FString UWorldCreationEditorMode::SelectToolName = TEXT("WorldCreation_SelectTool");
FString UWorldCreationEditorMode::WallToolName = TEXT("WorldCreation_WallTool");
FString UWorldCreationEditorMode::FloorToolName = TEXT("WorldCreation_FloorTool");
FString UWorldCreationEditorMode::StairToolName = TEXT("WorldCreation_StairTool");
FString UWorldCreationEditorMode::RampToolName = TEXT("WorldCreation_RampTool");
FString UWorldCreationEditorMode::ReferenceToolName = TEXT("WorldCreation_ReferenceTool");

UWorldCreationEditorMode::UWorldCreationEditorMode()
{
	FModuleManager::Get().LoadModule("EditorStyle");

	Info = FEditorModeInfo(UWorldCreationEditorMode::EM_WorldCreationEditorModeId,
		LOCTEXT("ModeName", "World Creation"),
		FSlateIcon(),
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

	const FWorldCreationEditorModeCommands& Commands = FWorldCreationEditorModeCommands::Get();

	// === 核心编辑工具 ===
	// 选择工具（默认激活）
	UWorldCreationSelectToolBuilder* SelectToolBuilder = NewObject<UWorldCreationSelectToolBuilder>(this);
	SelectToolBuilder->SetParentMode(this);
	RegisterTool(Commands.SelectTool, SelectToolName, SelectToolBuilder);

	// === 绘制工具 ===
	// 绘制墙体
	UWorldCreationWallToolBuilder* WallToolBuilder = NewObject<UWorldCreationWallToolBuilder>(this);
	WallToolBuilder->SetParentMode(this);
	RegisterTool(Commands.WallTool, WallToolName, WallToolBuilder);

	// 绘制楼板
	UWorldCreationFloorToolBuilder* FloorToolBuilder = NewObject<UWorldCreationFloorToolBuilder>(this);
	FloorToolBuilder->SetParentMode(this);
	RegisterTool(Commands.FloorTool, FloorToolName, FloorToolBuilder);

	// 绘制楼梯
	UWorldCreationStairToolBuilder* StairToolBuilder = NewObject<UWorldCreationStairToolBuilder>(this);
	StairToolBuilder->SetParentMode(this);
	RegisterTool(Commands.StairTool, StairToolName, StairToolBuilder);

	// 绘制斜坡
	UWorldCreationRampToolBuilder* RampToolBuilder = NewObject<UWorldCreationRampToolBuilder>(this);
	RampToolBuilder->SetParentMode(this);
	RegisterTool(Commands.RampTool, RampToolName, RampToolBuilder);

	// === 辅助工具 ===
	// 参考图像
	UWorldCreationReferenceToolBuilder* RefToolBuilder = NewObject<UWorldCreationReferenceToolBuilder>(this);
	RefToolBuilder->SetParentMode(this);
	RegisterTool(Commands.ReferenceTool, ReferenceToolName, RefToolBuilder);

	// 默认激活选择工具
	GetToolManager()->SelectActiveToolType(EToolSide::Left, SelectToolName);
}

void UWorldCreationEditorMode::CreateToolkit()
{
	Toolkit = MakeShareable(new FWorldCreationEditorModeToolkit);
}

TMap<FName, TArray<TSharedPtr<FUICommandInfo>>> UWorldCreationEditorMode::GetModeCommands() const
{
	return FWorldCreationEditorModeCommands::Get().GetCommands();
}

#undef LOCTEXT_NAMESPACE
