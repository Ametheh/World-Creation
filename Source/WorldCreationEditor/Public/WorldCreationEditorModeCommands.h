// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "Framework/Commands/Commands.h"

/**
 * WorldCreation 编辑器模式命令与快捷键
 */
class WORLDCREATIONEDITOR_API FWorldCreationEditorModeCommands : public TCommands<FWorldCreationEditorModeCommands>
{
public:
	FWorldCreationEditorModeCommands();

	virtual void RegisterCommands() override;
	static TMap<FName, TArray<TSharedPtr<FUICommandInfo>>> GetCommands();

	// === 核心编辑工具（显示在左侧工具栏） ===
	TSharedPtr<FUICommandInfo> SelectTool;      // 选择编辑工具
	TSharedPtr<FUICommandInfo> WallTool;        // 绘制墙体
	TSharedPtr<FUICommandInfo> FloorTool;       // 绘制楼板
	TSharedPtr<FUICommandInfo> StairTool;       // 绘制楼梯
	TSharedPtr<FUICommandInfo> RampTool;        // 绘制斜坡
	TSharedPtr<FUICommandInfo> BlockTool;       // 放置柱/过梁/掩体
	TSharedPtr<FUICommandInfo> RailingTool;     // 绘制护栏
	TSharedPtr<FUICommandInfo> RoofTool;        // 绘制屋顶
	TSharedPtr<FUICommandInfo> ReferenceTool;   // 参考图像

	// === 视口操作快捷键（不加入工具栏） ===
	TSharedPtr<FUICommandInfo> FloorLevelUp;    // PageUp：切换至上一楼层
	TSharedPtr<FUICommandInfo> FloorLevelDown;  // PageDown：切换至下一楼层
	TSharedPtr<FUICommandInfo> ConfirmAction;   // Enter：完成/闭合绘制
	TSharedPtr<FUICommandInfo> CancelAction;    // Esc：取消绘制或取消选中
	TSharedPtr<FUICommandInfo> UndoLastStep;    // Backspace：回退上一个点/段或删顶点
	TSharedPtr<FUICommandInfo> DeleteAction;    // Delete：删除选中构件/门洞
	TSharedPtr<FUICommandInfo> DuplicateAction; // Ctrl+D：复制选中构件

protected:
	TMap<FName, TArray<TSharedPtr<FUICommandInfo>>> Commands;
};
