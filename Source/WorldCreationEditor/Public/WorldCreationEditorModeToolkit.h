// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "Toolkits/BaseToolkit.h"
#include "WorldCreationEditorMode.h"
#include "WorldCreationMeshBaker.h"

class UWorldCreationSelectTool;
class UWorldCreationWallTool;
class UWorldCreationFloorTool;
class UWorldCreationStairTool;
class UWorldCreationRampTool;
class UWorldCreationBlockTool;
class UWorldCreationRailingTool;
class UWorldCreationRoofTool;
class UWorldCreationReferenceTool;

/**
 * WorldCreation Editor Mode Toolkit
 * 提供常驻多层工作平面控制栏、上下文 Slate 快捷按钮面板与动态参数属性视图
 */
class WORLDCREATIONEDITOR_API FWorldCreationEditorModeToolkit : public FModeToolkit
{
public:
	FWorldCreationEditorModeToolkit();

	/** FModeToolkit interface */
	virtual void Init(const TSharedPtr<IToolkitHost>& InitToolkitHost, TWeakObjectPtr<UEdMode> InOwningMode) override;
	virtual void GetToolPaletteNames(TArray<FName>& PaletteNames) const override;
	virtual TSharedPtr<SWidget> GetInlineContent() const override { return ToolkitWidget; }

	/** IToolkit interface */
	virtual FName GetToolkitFName() const override;
	virtual FText GetBaseToolkitName() const override;

protected:
	virtual void OnToolStarted(UInteractiveToolManager* Manager, UInteractiveTool* Tool) override;
	virtual void OnToolEnded(UInteractiveToolManager* Manager, UInteractiveTool* Tool) override;

private:
	void HandleToolPropertyModifiedDirectly(UObject* ChangedObject);
	UWorldCreationEditorMode* GetWorldCreationMode() const;
	UInteractiveTool* GetActiveTool() const;
	UWorldCreationSelectTool* GetSelectTool() const;
	UWorldCreationWallTool* GetWallTool() const;
	UWorldCreationFloorTool* GetFloorTool() const;
	UWorldCreationStairTool* GetStairTool() const;
	UWorldCreationRampTool* GetRampTool() const;
	UWorldCreationBlockTool* GetBlockTool() const;
	UWorldCreationRailingTool* GetRailingTool() const;
	UWorldCreationRoofTool* GetRoofTool() const;
	UWorldCreationReferenceTool* GetReferenceTool() const;

	TSharedRef<SWidget> BuildWorkPlaneSection();
	TSharedRef<SWidget> BuildContextActionsSection();

	bool bReplaceOriginalOnBake = false;
	bool bEnableNaniteOnBake = false;
	EWorldCreationBakeGrouping BakeGroupingMode = EWorldCreationBakeGrouping::SingleMerged;
};
