// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationEditorModeCommands.h"
#include "WorldCreationEditorMode.h"
#include "EditorStyleSet.h"
#include "Styling/SlateStyleRegistry.h"
#include "Styling/SlateStyle.h"

#define LOCTEXT_NAMESPACE "WorldCreationEditorModeCommands"

// 自定义样式集名称
static FName WorldCreationStyleName("WorldCreationStyle");

FWorldCreationEditorModeCommands::FWorldCreationEditorModeCommands()
	: TCommands<FWorldCreationEditorModeCommands>("WorldCreationEditorMode",
			NSLOCTEXT("WorldCreationEditorMode", "WorldCreationEditorModeCommands", "World Creation 建筑建模模式"),
		NAME_None,
		FAppStyle::GetAppStyleSetName())
{
}

void FWorldCreationEditorModeCommands::RegisterCommands()
{
	TArray <TSharedPtr<FUICommandInfo>>& ToolCommands = Commands.FindOrAdd(NAME_Default);

	// === 核心编辑工具 ===
	// 选择工具（默认激活）
	UI_COMMAND(SelectTool, 
		"选择", 
		"选择并编辑墙体、楼板、楼梯和坡道", 
		EUserInterfaceActionType::ToggleButton, 
		FInputChord());
	ToolCommands.Add(SelectTool);

	// === 绘制工具 ===
	// 绘制墙体
	UI_COMMAND(WallTool, 
		"墙体", 
		"点击放置点位以绘制墙体", 
		EUserInterfaceActionType::ToggleButton, 
		FInputChord());
	ToolCommands.Add(WallTool);

	// 绘制楼板
	UI_COMMAND(FloorTool, 
		"楼板", 
		"通过定义边界顶点绘制多边形楼板", 
		EUserInterfaceActionType::ToggleButton, 
		FInputChord());
	ToolCommands.Add(FloorTool);

	// 绘制楼梯
	UI_COMMAND(StairTool, 
		"楼梯", 
		"按指定高度与台阶数绘制楼梯", 
		EUserInterfaceActionType::ToggleButton, 
		FInputChord());
	ToolCommands.Add(StairTool);

	// 绘制斜坡
	UI_COMMAND(RampTool, 
		"坡道", 
		"按起始高度与终止高度绘制坡道", 
		EUserInterfaceActionType::ToggleButton, 
		FInputChord());
	ToolCommands.Add(RampTool);

	// === 辅助工具 ===
	// 参考图像
	UI_COMMAND(ReferenceTool, 
		"参考图", 
		"显示参考平面图叠加层以便描图", 
		EUserInterfaceActionType::ToggleButton, 
		FInputChord());
	ToolCommands.Add(ReferenceTool);
}

TMap<FName, TArray<TSharedPtr<FUICommandInfo>>> FWorldCreationEditorModeCommands::GetCommands()
{
	return FWorldCreationEditorModeCommands::Get().Commands;
}

#undef LOCTEXT_NAMESPACE
