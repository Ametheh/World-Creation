// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationEditorModeCommands.h"
#include "WorldCreationStyle.h"

#define LOCTEXT_NAMESPACE "WorldCreationEditorModeCommands"

FWorldCreationEditorModeCommands::FWorldCreationEditorModeCommands()
	: TCommands<FWorldCreationEditorModeCommands>(
		TEXT("WorldCreationEditorMode"),
		NSLOCTEXT("WorldCreationEditorMode", "WorldCreationEditorModeCommands", "World Creation 建筑建模模式"),
		NAME_None,
		FWorldCreationStyle::GetStyleSetName())
{
}

void FWorldCreationEditorModeCommands::RegisterCommands()
{
	TArray<TSharedPtr<FUICommandInfo>>& ToolCommands = Commands.FindOrAdd(NAME_Default);

	// === 6 大建模工具（对应 Resources/Icons/*.svg） ===
	UI_COMMAND(SelectTool,
		"选择",
		"选择并编辑墙体、楼板、楼梯和坡道（支持 Shift 多选、锚点拖拽与烘焙）",
		EUserInterfaceActionType::ToggleButton,
		FInputChord());
	ToolCommands.Add(SelectTool);

	UI_COMMAND(WallTool,
		"墙体",
		"点击放置点位以连续绘制墙体",
		EUserInterfaceActionType::ToggleButton,
		FInputChord());
	ToolCommands.Add(WallTool);

	UI_COMMAND(FloorTool,
		"楼板",
		"通过定义边界顶点绘制多边形楼板",
		EUserInterfaceActionType::ToggleButton,
		FInputChord());
	ToolCommands.Add(FloorTool);

	UI_COMMAND(StairTool,
		"楼梯",
		"按指定高度与台阶数绘制楼梯",
		EUserInterfaceActionType::ToggleButton,
		FInputChord());
	ToolCommands.Add(StairTool);

	UI_COMMAND(RampTool,
		"坡道",
		"按起始高度与终止高度绘制坡道",
		EUserInterfaceActionType::ToggleButton,
		FInputChord());
	ToolCommands.Add(RampTool);

	UI_COMMAND(BlockTool,
		"柱/掩体",
		"放置方柱、圆柱、过梁与半高/全高掩体块",
		EUserInterfaceActionType::ToggleButton,
		FInputChord());
	ToolCommands.Add(BlockTool);

	UI_COMMAND(RailingTool,
		"护栏",
		"连续绘制水平或斜向参数化护栏（支持扶手、中横杆与立柱间距）",
		EUserInterfaceActionType::ToggleButton,
		FInputChord());
	ToolCommands.Add(RailingTool);

	UI_COMMAND(RoofTool,
		"屋顶",
		"绘制单坡、双坡人字、四坡或平顶女儿墙屋顶，并支持闭合墙体一键生屋顶与山墙贴合",
		EUserInterfaceActionType::ToggleButton,
		FInputChord());
	ToolCommands.Add(RoofTool);

	UI_COMMAND(ReferenceTool,
		"参考图",
		"显示参考平面图叠加层以便描图",
		EUserInterfaceActionType::ToggleButton,
		FInputChord());
	ToolCommands.Add(ReferenceTool);

	// === 视口快捷键动作 ===
	UI_COMMAND(FloorLevelUp,
		"上一楼层",
		"将当前活动楼层与工作平面抬升一层",
		EUserInterfaceActionType::Button,
		FInputChord(EKeys::PageUp));

	UI_COMMAND(FloorLevelDown,
		"下一楼层",
		"将当前活动楼层与工作平面降低一层",
		EUserInterfaceActionType::Button,
		FInputChord(EKeys::PageDown));

	UI_COMMAND(ConfirmAction,
		"确认/闭合绘制",
		"完成当前楼板闭合或结束墙体连续绘制",
		EUserInterfaceActionType::Button,
		FInputChord(EKeys::Enter));

	UI_COMMAND(CancelAction,
		"取消操作",
		"取消当前绘制过程或取消全部选中",
		EUserInterfaceActionType::Button,
		FInputChord(EKeys::Escape));

	UI_COMMAND(UndoLastStep,
		"回退上一步顶点",
		"撤销正在绘制的最后一个顶点/墙段，或删除选中门洞/楼板顶点",
		EUserInterfaceActionType::Button,
		FInputChord(EKeys::BackSpace));

	UI_COMMAND(DeleteAction,
		"删除选中",
		"删除当前选中的建筑构件或门洞",
		EUserInterfaceActionType::Button,
		FInputChord(EKeys::Delete));

	UI_COMMAND(DuplicateAction,
		"复制选中",
		"复制当前选中的建筑构件（支持多选批量复制）",
		EUserInterfaceActionType::Button,
		FInputChord(EModifierKey::Control, EKeys::D));
}

TMap<FName, TArray<TSharedPtr<FUICommandInfo>>> FWorldCreationEditorModeCommands::GetCommands()
{
	return FWorldCreationEditorModeCommands::Get().Commands;
}

#undef LOCTEXT_NAMESPACE
