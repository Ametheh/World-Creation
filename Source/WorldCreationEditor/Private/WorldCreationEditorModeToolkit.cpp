// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationEditorModeToolkit.h"
#include "Tools/WorldCreationSelectTool.h"
#include "Tools/WorldCreationWallTool.h"
#include "Tools/WorldCreationFloorTool.h"
#include "Tools/WorldCreationStairTool.h"
#include "Tools/WorldCreationRampTool.h"
#include "Tools/WorldCreationBlockTool.h"
#include "Tools/WorldCreationRailingTool.h"
#include "Tools/WorldCreationRoofTool.h"
#include "Tools/WorldCreationReferenceTool.h"

#include "InteractiveToolManager.h"
#include "IDetailsView.h"
#include "EditorModeManager.h"
#include "Styling/AppStyle.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "WorldCreationEditorModeToolkit"

FWorldCreationEditorModeToolkit::FWorldCreationEditorModeToolkit()
{
}

UWorldCreationEditorMode* FWorldCreationEditorModeToolkit::GetWorldCreationMode() const
{
	return Cast<UWorldCreationEditorMode>(OwningEditorMode.Get());
}

UInteractiveTool* FWorldCreationEditorModeToolkit::GetActiveTool() const
{
	if (UWorldCreationEditorMode* Mode = GetWorldCreationMode())
	{
		if (UInteractiveToolManager* ToolMgr = Mode->GetToolManager())
		{
			return ToolMgr->GetActiveTool(EToolSide::Left);
		}
	}
	return nullptr;
}

UWorldCreationSelectTool* FWorldCreationEditorModeToolkit::GetSelectTool() const { return Cast<UWorldCreationSelectTool>(GetActiveTool()); }
UWorldCreationWallTool* FWorldCreationEditorModeToolkit::GetWallTool() const { return Cast<UWorldCreationWallTool>(GetActiveTool()); }
UWorldCreationFloorTool* FWorldCreationEditorModeToolkit::GetFloorTool() const { return Cast<UWorldCreationFloorTool>(GetActiveTool()); }
UWorldCreationStairTool* FWorldCreationEditorModeToolkit::GetStairTool() const { return Cast<UWorldCreationStairTool>(GetActiveTool()); }
UWorldCreationRampTool* FWorldCreationEditorModeToolkit::GetRampTool() const { return Cast<UWorldCreationRampTool>(GetActiveTool()); }
UWorldCreationBlockTool* FWorldCreationEditorModeToolkit::GetBlockTool() const { return Cast<UWorldCreationBlockTool>(GetActiveTool()); }
UWorldCreationRailingTool* FWorldCreationEditorModeToolkit::GetRailingTool() const { return Cast<UWorldCreationRailingTool>(GetActiveTool()); }
UWorldCreationRoofTool* FWorldCreationEditorModeToolkit::GetRoofTool() const { return Cast<UWorldCreationRoofTool>(GetActiveTool()); }
UWorldCreationReferenceTool* FWorldCreationEditorModeToolkit::GetReferenceTool() const { return Cast<UWorldCreationReferenceTool>(GetActiveTool()); }

void FWorldCreationEditorModeToolkit::Init(const TSharedPtr<IToolkitHost>& InitToolkitHost, TWeakObjectPtr<UEdMode> InOwningMode)
{
	FModeToolkit::Init(InitToolkitHost, InOwningMode);

	ToolkitWidget =
		SNew(SVerticalBox)
		// 1. 常驻多层楼层与工作平面控制区
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(4.0f, 4.0f, 4.0f, 2.0f)
		[
			BuildWorkPlaneSection()
		]
		// 2. 上下文工具快捷操作按钮区
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(4.0f, 2.0f, 4.0f, 4.0f)
		[
			BuildContextActionsSection()
		]
		// 3. 当前激活工具的属性面板
		+ SVerticalBox::Slot()
		.FillHeight(1.0f)
		[
			DetailsView.IsValid() ? DetailsView.ToSharedRef() : SNullWidget::NullWidget
		];
}

void FWorldCreationEditorModeToolkit::OnToolStarted(UInteractiveToolManager* Manager, UInteractiveTool* Tool)
{
	FModeToolkit::OnToolStarted(Manager, Tool);
	if (Tool)
	{
		Tool->OnPropertyModifiedDirectlyByTool.AddSP(this, &FWorldCreationEditorModeToolkit::HandleToolPropertyModifiedDirectly);
	}
}

void FWorldCreationEditorModeToolkit::OnToolEnded(UInteractiveToolManager* Manager, UInteractiveTool* Tool)
{
	if (Tool)
	{
		Tool->OnPropertyModifiedDirectlyByTool.RemoveAll(this);
	}
	FModeToolkit::OnToolEnded(Manager, Tool);
}

void FWorldCreationEditorModeToolkit::HandleToolPropertyModifiedDirectly(UObject* ChangedObject)
{
	if (DetailsView.IsValid())
	{
		DetailsView->InvalidateCachedState();
	}
}

TSharedRef<SWidget> FWorldCreationEditorModeToolkit::BuildWorkPlaneSection()
{
	return SNew(SBorder)
		.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
		.Padding(FMargin(8.0f, 6.0f))
		[
			SNew(SVerticalBox)
			// 标题 + 楼层步进
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 0.0f, 0.0f, 6.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(0.0f, 0.0f, 6.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("WorkPlaneHeader", "楼层工作面"))
					.Font(FAppStyle::GetFontStyle("DetailsView.CategoryFontStyle"))
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(2.0f, 0.0f)
				[
					SNew(SButton)
					.ButtonStyle(FAppStyle::Get(), "SimpleButton")
					.ToolTipText(LOCTEXT("FloorDownTip", "切换到下一层 (PageDown)"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationEditorMode* Mode = GetWorldCreationMode()) Mode->StepFloorLevel(-1);
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Text(LOCTEXT("FloorDownBtn", "▼"))
					]
				]
				+ SHorizontalBox::Slot()
				.FillWidth(1.0f)
				.VAlign(VAlign_Center)
				.HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Text_Lambda([this]() -> FText
					{
						if (UWorldCreationEditorMode* Mode = GetWorldCreationMode())
						{
							return FText::FromString(FString::Printf(TEXT("%s  (Z = %.0f cm)"),
								*Mode->GetActiveFloorDisplayName(), Mode->GetActiveWorkPlaneZ()));
						}
						return LOCTEXT("DefaultFloorText", "1F (Z = 0 cm)");
					})
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(2.0f, 0.0f)
				[
					SNew(SButton)
					.ButtonStyle(FAppStyle::Get(), "SimpleButton")
					.ToolTipText(LOCTEXT("FloorUpTip", "切换到上一层 (PageUp)"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationEditorMode* Mode = GetWorldCreationMode()) Mode->StepFloorLevel(1);
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Text(LOCTEXT("FloorUpBtn", "▲"))
					]
				]
			]

			// 层高 + 锁定平面 + 显示网格
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 0.0f, 0.0f, 4.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(0.0f, 0.0f, 4.0f, 0.0f)
				[
					SNew(STextBlock).Text(LOCTEXT("StoryHeightLabel", "层高:"))
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(0.0f, 0.0f, 8.0f, 0.0f)
				[
					SNew(SBox)
					.WidthOverride(72.0f)
					[
						SNew(SSpinBox<float>)
						.MinValue(50.0f)
						.MaxValue(2000.0f)
						.Delta(10.0f)
						.Value_Lambda([this]() -> float
						{
							return GetWorldCreationMode() ? GetWorldCreationMode()->StoryHeight : 300.0f;
						})
						.OnValueCommitted_Lambda([this](float NewVal, ETextCommit::Type)
						{
							if (UWorldCreationEditorMode* Mode = GetWorldCreationMode()) Mode->SetStoryHeight(NewVal);
						})
					]
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(0.0f, 0.0f, 8.0f, 0.0f)
				[
					SNew(SCheckBox)
					.ToolTipText(LOCTEXT("LockWorkPlaneTip", "开启后绘制点强制投影至当前楼层高度 Z，空关卡或搭建多层建筑时更稳定"))
					.IsChecked_Lambda([this]() -> ECheckBoxState
					{
						return (GetWorldCreationMode() && GetWorldCreationMode()->bLockToWorkPlane) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
					})
					.OnCheckStateChanged_Lambda([this](ECheckBoxState NewState)
					{
						if (UWorldCreationEditorMode* Mode = GetWorldCreationMode()) Mode->bLockToWorkPlane = (NewState == ECheckBoxState::Checked);
					})
					[
						SNew(STextBlock).Text(LOCTEXT("LockWorkPlaneText", "锁定工作面"))
					]
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					SNew(SCheckBox)
					.ToolTipText(LOCTEXT("ShowGridTip", "在非 0 高度楼层绘制淡蓝色参考平面网格"))
					.IsChecked_Lambda([this]() -> ECheckBoxState
					{
						return (GetWorldCreationMode() && GetWorldCreationMode()->bShowWorkPlaneGrid) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
					})
					.OnCheckStateChanged_Lambda([this](ECheckBoxState NewState)
					{
						if (UWorldCreationEditorMode* Mode = GetWorldCreationMode()) Mode->bShowWorkPlaneGrid = (NewState == ECheckBoxState::Checked);
					})
					[
						SNew(STextBlock).Text(LOCTEXT("ShowGridText", "网格"))
					]
				]
			]

			// 视图隔离选项
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(0.0f, 0.0f, 12.0f, 0.0f)
				[
					SNew(SCheckBox)
					.ToolTipText(LOCTEXT("IsolateFloorTip", "仅显示当前楼层的白盒构件（退出模式后自动恢复）"))
					.IsChecked_Lambda([this]() -> ECheckBoxState
					{
						return (GetWorldCreationMode() && GetWorldCreationMode()->bIsolateActiveFloor) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
					})
					.OnCheckStateChanged_Lambda([this](ECheckBoxState NewState)
					{
						if (UWorldCreationEditorMode* Mode = GetWorldCreationMode()) Mode->SetIsolateActiveFloor(NewState == ECheckBoxState::Checked);
					})
					[
						SNew(STextBlock).Text(LOCTEXT("IsolateFloorText", "仅显当前层"))
					]
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					SNew(SCheckBox)
					.ToolTipText(LOCTEXT("HideUpperTip", "隐藏高于当前楼层的构件，便于俯视编辑下层室内空间"))
					.IsChecked_Lambda([this]() -> ECheckBoxState
					{
						return (GetWorldCreationMode() && GetWorldCreationMode()->bHideUpperFloors) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
					})
					.OnCheckStateChanged_Lambda([this](ECheckBoxState NewState)
					{
						if (UWorldCreationEditorMode* Mode = GetWorldCreationMode()) Mode->SetHideUpperFloors(NewState == ECheckBoxState::Checked);
					})
					[
						SNew(STextBlock).Text(LOCTEXT("HideUpperText", "隐藏上层(剖切)"))
					]
				]
			]

			// 整层复制、Outliner 归档与白盒刻度材质快捷行
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 6.0f, 0.0f, 0.0f)
			[
				SNew(SWrapBox)
				.UseAllottedSize(true)
				.InnerSlotPadding(FVector2D(4.0f, 4.0f))
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("DupFloorUpBtn", "整层→上层"))
					.ToolTipText(LOCTEXT("DupFloorUpTip", "将当前楼层全部白盒构件一键复制到上一层 (+1F) 并切换至目标层（可 Ctrl+Z 撤回）"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationEditorMode* Mode = GetWorldCreationMode()) Mode->DuplicateActiveFloor(1, true);
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("DupFloorDownBtn", "整层→下层"))
					.ToolTipText(LOCTEXT("DupFloorDownTip", "将当前楼层全部白盒构件一键复制到下一层 (-1F) 并切换至目标层"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationEditorMode* Mode = GetWorldCreationMode()) Mode->DuplicateActiveFloor(-1, true);
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("OrganizeOutlinerBtn", "整理Outliner"))
					.ToolTipText(LOCTEXT("OrganizeOutlinerTip", "将关卡内全部 WorldCreation 构件按 WorldCreation/<楼层>/<类型> 自动归档"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationEditorMode* Mode = GetWorldCreationMode()) Mode->OrganizeAllOutlinerFolders();
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("ApplyWhiteboxMatBtn", "套用白盒刻度材质"))
					.ToolTipText(LOCTEXT("ApplyWhiteboxMatTip", "纯代码在 /Game/WorldCreation/Materials/ 生成 1m/50cm/10cm 网格刻度材质并套用到默认槽位及当前关卡（支持烘焙与打包）"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationEditorMode* Mode = GetWorldCreationMode()) Mode->GenerateAndApplyWhiteboxMaterialPalette(true);
						return FReply::Handled();
					})
				]
			]
		];
}

TSharedRef<SWidget> FWorldCreationEditorModeToolkit::BuildContextActionsSection()
{
	return SNew(SBorder)
		.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
		.Padding(FMargin(8.0f, 6.0f))
		[
			SNew(SVerticalBox)

			// === SelectTool 快捷操作区 ===
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SVerticalBox)
				.Visibility_Lambda([this]() { return GetSelectTool() ? EVisibility::Visible : EVisibility::Collapsed; })

				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 0.0f, 0.0f, 4.0f)
				[
					SNew(SWrapBox)
					.UseAllottedSize(true)
					.InnerSlotPadding(FVector2D(4.0f, 4.0f))
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("SelectAllFloorBtn", "全选本层"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->SelectAllOnActiveFloor();
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("ClearSelBtn", "取消选中"))
						.IsEnabled_Lambda([this]() { return GetSelectTool() && GetSelectTool()->HasSelection(); })
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->ClearSelection();
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("DeleteSelBtn", "删除选中 (Del)"))
						.IsEnabled_Lambda([this]() { return GetSelectTool() && (GetSelectTool()->HasSelection() || GetSelectTool()->HasSelectedOpening()); })
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->DeleteSelected();
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("DupSelBtn", "复制 (Ctrl+D)"))
						.IsEnabled_Lambda([this]() { return GetSelectTool() && GetSelectTool()->HasSelection(); })
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->DuplicateSelected();
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("ArrayDupBtn", "执行阵列复制"))
						.ToolTipText(LOCTEXT("ArrayDupTip", "按下方「阵列复制」参数（副本数量与 X/Y/Z 步进偏移）线性复制当前选中构件"))
						.IsEnabled_Lambda([this]() { return GetSelectTool() && GetSelectTool()->HasSelection(); })
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->ArrayDuplicateSelected();
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("FlipWallFaceBtn", "翻转墙面朝向"))
						.ToolTipText(LOCTEXT("FlipWallFaceTip", "互换选中墙体的外墙面 (+Y) 与内墙面 (-Y) 朝向"))
						.Visibility_Lambda([this]() { return (GetSelectTool() && GetSelectTool()->HasSelectedWall()) ? EVisibility::Visible : EVisibility::Collapsed; })
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->FlipSelectedWallsFacing();
							return FReply::Handled();
						})
					]
				]

				// 按类型快选本层构件
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 0.0f, 0.0f, 4.0f)
				[
					SNew(SWrapBox)
					.UseAllottedSize(true)
					.InnerSlotPadding(FVector2D(4.0f, 4.0f))
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("SelWallsBtn", "选本层墙"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->SelectByTypeOnActiveFloor(EBuildActorType::Wall);
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("SelFloorsBtn", "选楼板"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->SelectByTypeOnActiveFloor(EBuildActorType::Floor);
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("SelStairsBtn", "选楼梯"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->SelectByTypeOnActiveFloor(EBuildActorType::Stair);
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("SelBlocksBtn", "选柱/掩体"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->SelectByTypeOnActiveFloor(EBuildActorType::Block);
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("SelRailingsBtn", "选护栏"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->SelectByTypeOnActiveFloor(EBuildActorType::Railing);
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("SelRoofsBtn", "选屋顶"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->SelectByTypeOnActiveFloor(EBuildActorType::Roof);
							return FReply::Handled();
						})
					]
				]

				// 建筑拓扑联动快捷区（闭合房间生成地板/天花板、楼梯井挖洞、清楼板洞口）
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 2.0f, 0.0f, 4.0f)
				[
					SNew(SWrapBox)
					.UseAllottedSize(true)
					.InnerSlotPadding(FVector2D(4.0f, 4.0f))
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("SelectGenFloorBtn", "闭合墙体→地板"))
						.ToolTipText(LOCTEXT("SelectGenFloorTip", "自动检测当前楼层（或已选墙体）的闭合房间并一键生成地板"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->GenerateSlabsFromWalls(false);
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("SelectGenCeilBtn", "闭合墙体→天花板"))
						.ToolTipText(LOCTEXT("SelectGenCeilTip", "自动检测闭合房间并在墙顶一键生成天花板"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->GenerateSlabsFromWalls(true);
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("CutStairwellBtn", "按楼梯挖上层洞口"))
						.Visibility_Lambda([this]() { return (GetSelectTool() && GetSelectTool()->HasSelectedStairOrRamp()) ? EVisibility::Visible : EVisibility::Collapsed; })
						.ToolTipText(LOCTEXT("CutStairwellTip", "根据当前选中的楼梯/坡道尺寸，自动在上方楼板挖出楼梯井洞口"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->CutStairwellHoleForSelected();
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("GenStairRailingsBtn", "生成两侧护栏"))
						.Visibility_Lambda([this]() { return (GetSelectTool() && GetSelectTool()->HasSelectedStairOrRamp()) ? EVisibility::Visible : EVisibility::Collapsed; })
						.ToolTipText(LOCTEXT("GenStairRailingsTip", "沿当前选中的楼梯/坡道左右两侧自动生成斜向护栏"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->GenerateRailingsForSelectedStairOrRamp();
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("GenFloorEdgeRailingsBtn", "沿楼板边缘生成护栏"))
						.Visibility_Lambda([this]() { return (GetSelectTool() && GetSelectTool()->HasSelectedFloor()) ? EVisibility::Visible : EVisibility::Collapsed; })
						.ToolTipText(LOCTEXT("GenFloorEdgeRailingsTip", "沿楼板无墙外边缘自动生成护栏（自动跳过已有墙体/护栏边）"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->GenerateRailingsForSelectedFloor(false);
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("GenFloorHoleRailingsBtn", "沿洞口生成护栏"))
						.Visibility_Lambda([this]() { return (GetSelectTool() && GetSelectTool()->HasSelectedFloorWithHoles()) ? EVisibility::Visible : EVisibility::Collapsed; })
						.ToolTipText(LOCTEXT("GenFloorHoleRailingsTip", "沿楼板楼梯井/天井洞口边缘自动生成护栏"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->GenerateRailingsForSelectedFloor(true);
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("ClearFloorHolesBtn", "清除楼板洞口"))
						.Visibility_Lambda([this]() { return (GetSelectTool() && GetSelectTool()->HasSelectedFloorWithHoles()) ? EVisibility::Visible : EVisibility::Collapsed; })
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->ClearHolesOnSelectedFloor();
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("FitWallsToRoofSelBtn", "贴合下方山墙至屋顶"))
						.Visibility_Lambda([this]() { return (GetSelectTool() && GetSelectTool()->HasSelectedRoof()) ? EVisibility::Visible : EVisibility::Collapsed; })
						.ToolTipText(LOCTEXT("FitWallsToRoofSelTip", "自动将选中屋顶下方的直线墙体设为斜顶/双坡山墙以无缝密封"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->FitWallsToSelectedRoof();
							return FReply::Handled();
						})
					]
				]

				// 门窗预设快捷栏（仅在门洞模式下显示）
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 2.0f, 0.0f, 4.0f)
				[
					SNew(SVerticalBox)
					.Visibility_Lambda([this]() { return (GetSelectTool() && GetSelectTool()->IsDoorModeEnabled()) ? EVisibility::Visible : EVisibility::Collapsed; })
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 4.0f)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("DoorPresetHeader", "门窗快捷预设（支持拱形与门窗框）"))
						.Font(FAppStyle::GetFontStyle("DetailsView.CategoryFontStyle"))
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(SWrapBox)
						.UseAllottedSize(true)
						.InnerSlotPadding(FVector2D(4.0f, 4.0f))
						+ SWrapBox::Slot()
						[
							SNew(SButton)
							.Text(LOCTEXT("PresetSingleDoor", "单开门 90×210"))
							.OnClicked_Lambda([this]() -> FReply
							{
								if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->ApplyOpeningPreset(90, 210, 0, EWallOpeningShape::Rectangle, false);
								return FReply::Handled();
							})
						]
						+ SWrapBox::Slot()
						[
							SNew(SButton)
							.Text(LOCTEXT("PresetFramedDoor", "带门扇 95×215"))
							.OnClicked_Lambda([this]() -> FReply
							{
								if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->ApplyOpeningPreset(95, 215, 0, EWallOpeningShape::Rectangle, true, EWallOpeningFillType::DoorLeaf);
								return FReply::Handled();
							})
						]
						+ SWrapBox::Slot()
						[
							SNew(SButton)
							.Text(LOCTEXT("PresetDoubleDoor", "双开门 180×220"))
							.OnClicked_Lambda([this]() -> FReply
							{
								if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->ApplyOpeningPreset(180, 220, 0, EWallOpeningShape::Rectangle, true, EWallOpeningFillType::None);
								return FReply::Handled();
							})
						]
						+ SWrapBox::Slot()
						[
							SNew(SButton)
							.Text(LOCTEXT("PresetWindow", "玻璃窗 150×120"))
							.OnClicked_Lambda([this]() -> FReply
							{
								if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->ApplyOpeningPreset(150, 120, 90, EWallOpeningShape::Rectangle, true, EWallOpeningFillType::GlassPane);
								return FReply::Handled();
							})
						]
						+ SWrapBox::Slot()
						[
							SNew(SButton)
							.Text(LOCTEXT("PresetRoundArch", "圆拱门 120×240"))
							.OnClicked_Lambda([this]() -> FReply
							{
								if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->ApplyOpeningPreset(120, 240, 0, EWallOpeningShape::RoundArch, true);
								return FReply::Handled();
							})
						]
						+ SWrapBox::Slot()
						[
							SNew(SButton)
							.Text(LOCTEXT("PresetPointedArch", "尖拱门 120×260"))
							.OnClicked_Lambda([this]() -> FReply
							{
								if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->ApplyOpeningPreset(120, 260, 0, EWallOpeningShape::PointedArch, true);
								return FReply::Handled();
							})
						]
						+ SWrapBox::Slot()
						[
							SNew(SButton)
							.Text(LOCTEXT("DeleteOpeningBtn", "删除门洞"))
							.IsEnabled_Lambda([this]() { return GetSelectTool() && GetSelectTool()->HasSelectedOpening(); })
							.OnClicked_Lambda([this]() -> FReply
							{
								if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->DeleteSelectedOpening();
								return FReply::Handled();
							})
						]
					]
				]

				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 2.0f)
				[
					SNew(SSeparator)
				]

				// StaticMesh 烘焙快捷区
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 4.0f, 0.0f, 2.0f)
				[
					SNew(SWrapBox)
					.UseAllottedSize(true)
					.InnerSlotPadding(FVector2D(4.0f, 4.0f))
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text_Lambda([this]()
						{
							switch (BakeGroupingMode)
							{
							case EWorldCreationBakeGrouping::ByFloor:        return LOCTEXT("BakeGrpFloor", "分组: 按楼层");
							case EWorldCreationBakeGrouping::ByActorType:    return LOCTEXT("BakeGrpType", "分组: 按类型");
							case EWorldCreationBakeGrouping::ByFloorAndType: return LOCTEXT("BakeGrpBoth", "分组: 按层+类型");
							default:                                         return LOCTEXT("BakeGrpSingle", "分组: 单个合并");
							}
						})
						.ToolTipText(LOCTEXT("BakeGrpTip", "点击循环切换烘焙分组策略（单个合并 / 按楼层 / 按类型 / 按楼层与类型）"))
						.OnClicked_Lambda([this]() -> FReply
						{
							BakeGroupingMode = static_cast<EWorldCreationBakeGrouping>((static_cast<uint8>(BakeGroupingMode) + 1) % 4);
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("BakeSelectedBtn", "烘焙选中 StaticMesh"))
						.IsEnabled_Lambda([this]() { return GetSelectTool() && GetSelectTool()->HasSelection(); })
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->BakeSelectedToStaticMesh(bReplaceOriginalOnBake, BakeGroupingMode, bEnableNaniteOnBake);
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("BakeAllBtn", "烘焙全部 StaticMesh"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->BakeAllToStaticMesh(bReplaceOriginalOnBake, BakeGroupingMode, bEnableNaniteOnBake);
							return FReply::Handled();
						})
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 2.0f, 0.0f, 2.0f)
				[
					SNew(SWrapBox)
					.UseAllottedSize(true)
					.InnerSlotPadding(FVector2D(8.0f, 2.0f))
					+ SWrapBox::Slot()
					[
						SNew(SCheckBox)
						.IsChecked_Lambda([this]() { return bReplaceOriginalOnBake ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
						.OnCheckStateChanged_Lambda([this](ECheckBoxState NewState) { bReplaceOriginalOnBake = (NewState == ECheckBoxState::Checked); })
						[
							SNew(STextBlock).Text(LOCTEXT("ReplaceAfterBakeText", "替换为 StaticMeshActor"))
						]
					]
					+ SWrapBox::Slot()
					[
						SNew(SCheckBox)
						.IsChecked_Lambda([this]() { return bEnableNaniteOnBake ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
						.OnCheckStateChanged_Lambda([this](ECheckBoxState NewState) { bEnableNaniteOnBake = (NewState == ECheckBoxState::Checked); })
						[
							SNew(STextBlock).Text(LOCTEXT("EnableNaniteBakeText", "启用 Nanite"))
						]
					]
				]
				// Prefab JSON 模板库 & 白盒关卡体检
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 4.0f, 0.0f, 0.0f)
				[
					SNew(SWrapBox)
					.UseAllottedSize(true)
					.InnerSlotPadding(FVector2D(4.0f, 4.0f))
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("SavePrefabJsonBtn", "保存为模板 (.json)"))
						.IsEnabled_Lambda([this]() { return GetSelectTool() && GetSelectTool()->HasSelection(); })
						.ToolTipText(LOCTEXT("SavePrefabJsonTip", "将当前选中构件归一化原点并导出为可复用白盒 JSON 模板（与 AI 蓝图协议统一）"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->SaveSelectedAsPrefabJson();
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("ImportPrefabJsonBtn", "导入白盒模板 (.json)"))
						.ToolTipText(LOCTEXT("ImportPrefabJsonTip", "从 .json 文件导入白盒模板或 AI 生成关卡至当前活动楼层（可 Ctrl+Z 撤回）"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->ImportPrefabFromJson();
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("ValidateLevelBtn", "一键白盒体检"))
						.ToolTipText(LOCTEXT("ValidateLevelTip", "检查当前关卡超坡度楼梯/坡道、门洞越界、悬空楼梯与退化几何体"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->RunLevelValidation();
							return FReply::Handled();
						})
					]
				]
			]

			// === WallTool 快捷操作区 ===
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SVerticalBox)
				.Visibility_Lambda([this]() { return GetWallTool() ? EVisibility::Visible : EVisibility::Collapsed; })
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 0.0f, 0.0f, 4.0f)
				[
					SNew(SWrapBox)
					.UseAllottedSize(true)
					.InnerSlotPadding(FVector2D(4.0f, 4.0f))
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text_Lambda([this]()
						{
							return (GetWallTool() && GetWallTool()->GetDrawMode() == EWallDrawMode::Polyline)
								? LOCTEXT("WallModePolyOn", "● 连续折线")
								: LOCTEXT("WallModePolyOff", "连续折线");
						})
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationWallTool* Tool = GetWallTool()) Tool->SetDrawMode(EWallDrawMode::Polyline);
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text_Lambda([this]()
						{
							return (GetWallTool() && GetWallTool()->GetDrawMode() == EWallDrawMode::Rectangle)
								? LOCTEXT("WallModeRectOn", "● 矩形房间")
								: LOCTEXT("WallModeRectOff", "矩形房间");
						})
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationWallTool* Tool = GetWallTool()) Tool->SetDrawMode(EWallDrawMode::Rectangle);
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text_Lambda([this]()
						{
							return (GetWallTool() && GetWallTool()->GetDrawMode() == EWallDrawMode::Arc)
								? LOCTEXT("WallModeArcOn", "● 弧形墙")
								: LOCTEXT("WallModeArcOff", "弧形墙");
						})
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationWallTool* Tool = GetWallTool()) Tool->SetDrawMode(EWallDrawMode::Arc);
							return FReply::Handled();
						})
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SWrapBox)
					.UseAllottedSize(true)
					.InnerSlotPadding(FVector2D(4.0f, 4.0f))
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("WallFinishBtn", "结束当前段 (Enter)"))
						.IsEnabled_Lambda([this]() { return GetWallTool() && GetWallTool()->IsCurrentlyDrawing(); })
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationWallTool* Tool = GetWallTool()) Tool->FinishCurrentChain();
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("WallUndoSegBtn", "回退上一墙段 (Backspace)"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationWallTool* Tool = GetWallTool()) Tool->UndoLastWallSegment();
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("WallGenFloorBtn", "闭合墙体→地板"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationWallTool* Tool = GetWallTool()) Tool->GenerateSlabsFromClosedWalls(false);
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("WallGenCeilBtn", "闭合墙体→天花板"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationWallTool* Tool = GetWallTool()) Tool->GenerateSlabsFromClosedWalls(true);
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					.VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("WallWheelHint", "Ctrl+滚轮 调墙厚 / Shift+滚轮 调墙高（10cm/格）"))
					]
				]
			]

			// === FloorTool 快捷操作区 ===
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SWrapBox)
				.Visibility_Lambda([this]() { return GetFloorTool() ? EVisibility::Visible : EVisibility::Collapsed; })
				.UseAllottedSize(true)
				.InnerSlotPadding(FVector2D(4.0f, 4.0f))
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text_Lambda([this]() -> FText
					{
						return (GetFloorTool() && GetFloorTool()->IsCutHoleMode())
							? LOCTEXT("FloorCutHoleOn", "开洞模式：开启")
							: LOCTEXT("FloorCutHoleOff", "开洞模式：关闭");
					})
					.ToolTipText(LOCTEXT("FloorCutHoleTip", "开启后，在已有楼板区域内绘制多边形即可挖出楼梯井/天井洞口"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationFloorTool* Tool = GetFloorTool()) Tool->ToggleCutHoleMode();
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("FloorCloseBtn", "闭合生成/挖洞 (Enter)"))
					.IsEnabled_Lambda([this]() { return GetFloorTool() && GetFloorTool()->GetCurrentVertexCount() >= 3; })
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationFloorTool* Tool = GetFloorTool()) Tool->TriggerClosePolygon();
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("FloorUndoVertBtn", "回退顶点 (Backspace)"))
					.IsEnabled_Lambda([this]() { return GetFloorTool() && GetFloorTool()->GetCurrentVertexCount() > 0; })
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationFloorTool* Tool = GetFloorTool()) Tool->RemoveLastVertex();
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("FloorCancelBtn", "取消绘制 (Esc)"))
					.IsEnabled_Lambda([this]() { return GetFloorTool() && GetFloorTool()->GetCurrentVertexCount() > 0; })
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationFloorTool* Tool = GetFloorTool()) Tool->CancelDrawing();
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("FloorGenFromWallBtn", "闭合墙体→地板"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationFloorTool* Tool = GetFloorTool()) Tool->GenerateSlabsFromClosedWalls(false);
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("FloorGenCeilBtn", "闭合墙体→天花板"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationFloorTool* Tool = GetFloorTool()) Tool->GenerateSlabsFromClosedWalls(true);
						return FReply::Handled();
					})
				]
			]

			// === StairTool / RampTool 快捷操作区 ===
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SVerticalBox)
				.Visibility_Lambda([this]() { return (GetStairTool() || GetRampTool()) ? EVisibility::Visible : EVisibility::Collapsed; })
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 0.0f, 0.0f, 4.0f)
				[
					SNew(SWrapBox)
					.Visibility_Lambda([this]() { return GetStairTool() ? EVisibility::Visible : EVisibility::Collapsed; })
					.UseAllottedSize(true)
					.InnerSlotPadding(FVector2D(4.0f, 4.0f))
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text_Lambda([this]() { return (GetStairTool() && GetStairTool()->GetStairShape() == EWorldCreationStairShape::Straight) ? LOCTEXT("StairStraightOn", "● 直跑") : LOCTEXT("StairStraightOff", "直跑"); })
						.OnClicked_Lambda([this]() -> FReply { if (UWorldCreationStairTool* T = GetStairTool()) T->SetStairShape(EWorldCreationStairShape::Straight); return FReply::Handled(); })
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text_Lambda([this]() { return (GetStairTool() && GetStairTool()->GetStairShape() == EWorldCreationStairShape::LShape) ? LOCTEXT("StairLOn", "● L型") : LOCTEXT("StairLOff", "L型"); })
						.OnClicked_Lambda([this]() -> FReply { if (UWorldCreationStairTool* T = GetStairTool()) T->SetStairShape(EWorldCreationStairShape::LShape); return FReply::Handled(); })
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text_Lambda([this]() { return (GetStairTool() && GetStairTool()->GetStairShape() == EWorldCreationStairShape::UShape) ? LOCTEXT("StairUOn", "● U型") : LOCTEXT("StairUOff", "U型"); })
						.OnClicked_Lambda([this]() -> FReply { if (UWorldCreationStairTool* T = GetStairTool()) T->SetStairShape(EWorldCreationStairShape::UShape); return FReply::Handled(); })
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text_Lambda([this]() { return (GetStairTool() && GetStairTool()->GetStairShape() == EWorldCreationStairShape::Spiral) ? LOCTEXT("StairSpiralOn", "● 旋转") : LOCTEXT("StairSpiralOff", "旋转"); })
						.OnClicked_Lambda([this]() -> FReply { if (UWorldCreationStairTool* T = GetStairTool()) T->SetStairShape(EWorldCreationStairShape::Spiral); return FReply::Handled(); })
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text_Lambda([this]() { return (GetStairTool() && GetStairTool()->IsOpenSlabStyle()) ? LOCTEXT("StairOpenOn", "样式: 悬挑折板") : LOCTEXT("StairSolidOn", "样式: 实心落地"); })
						.OnClicked_Lambda([this]() -> FReply { if (UWorldCreationStairTool* T = GetStairTool()) T->ToggleOpenSlabStyle(); return FReply::Handled(); })
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SWrapBox)
					.UseAllottedSize(true)
					.InnerSlotPadding(FVector2D(4.0f, 4.0f))
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("FitStoryHeightBtn", "一键匹配当前层高"))
						.ToolTipText(LOCTEXT("FitStoryHeightTip", "将楼梯/坡道高度自动设为当前楼层层高（楼梯同步按 17cm 最佳踏步高推算台阶数）"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationStairTool* StairTool = GetStairTool()) StairTool->FitToActiveStoryHeight();
							else if (UWorldCreationRampTool* RampTool = GetRampTool()) RampTool->FitToActiveStoryHeight();
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					.VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("StairRampHint", "左键拖动生成（超 44.7° 自动标红预警）| 楼梯：Ctrl+滚轮 调宽 / Shift+滚轮 调高"))
					]
				]
			]

			// === BlockTool 柱/过梁/掩体预设区 ===
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SWrapBox)
				.Visibility_Lambda([this]() { return GetBlockTool() ? EVisibility::Visible : EVisibility::Collapsed; })
				.UseAllottedSize(true)
				.InnerSlotPadding(FVector2D(4.0f, 4.0f))
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("BlockSquareColBtn", "方柱 40×40"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationBlockTool* Tool = GetBlockTool()) Tool->ApplyPreset(EWorldCreationBlockShape::SquareColumn, 40, 40, 300, 0, true, TEXT("方柱 40×40（自动层高）"));
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("BlockRoundColBtn", "圆柱 Ø50"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationBlockTool* Tool = GetBlockTool()) Tool->ApplyPreset(EWorldCreationBlockShape::RoundColumn, 50, 50, 300, 0, true, TEXT("圆柱 Ø50（自动层高）"));
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("BlockBeamBtn", "贴顶过梁"))
					.ToolTipText(LOCTEXT("BlockBeamTip", "自动贴齐当前层顶，支持拖拉两点直接跨距生成横梁"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationBlockTool* Tool = GetBlockTool()) Tool->ApplyPreset(EWorldCreationBlockShape::Beam, 300, 30, 40, -1, false, TEXT("贴顶过梁（拖拉跨距）"));
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("BlockHalfCoverBtn", "半高掩体 110cm"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationBlockTool* Tool = GetBlockTool()) Tool->ApplyPreset(EWorldCreationBlockShape::CoverBox, 180, 50, 110, 0, false, TEXT("半高掩体 180×50×110"));
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("BlockFullCoverBtn", "全高掩体 220cm"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationBlockTool* Tool = GetBlockTool()) Tool->ApplyPreset(EWorldCreationBlockShape::CoverBox, 180, 50, 220, 0, false, TEXT("全高掩体 180×50×220"));
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("BlockPedestalBtn", "箱体/台座"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationBlockTool* Tool = GetBlockTool()) Tool->ApplyPreset(EWorldCreationBlockShape::CoverBox, 120, 120, 100, 0, false, TEXT("箱体/台座 120×120×100"));
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("BlockRot45Btn", "旋转 +45°"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationBlockTool* Tool = GetBlockTool()) Tool->RotateYaw(45);
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("BlockRot90Btn", "旋转 +90°"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationBlockTool* Tool = GetBlockTool()) Tool->RotateYaw(90);
						return FReply::Handled();
					})
				]
			]

			// === RailingTool 护栏快捷操作区 ===
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SWrapBox)
				.Visibility_Lambda([this]() { return GetRailingTool() ? EVisibility::Visible : EVisibility::Collapsed; })
				.UseAllottedSize(true)
				.InnerSlotPadding(FVector2D(4.0f, 4.0f))
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("RailingFinishBtn", "结束当前段 (Enter)"))
					.IsEnabled_Lambda([this]() { return GetRailingTool() && GetRailingTool()->IsCurrentlyDrawing(); })
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationRailingTool* Tool = GetRailingTool()) Tool->FinishCurrentChain();
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("RailingUndoBtn", "回退上一护栏段 (Backspace)"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationRailingTool* Tool = GetRailingTool()) Tool->UndoLastSegment();
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("RailingCancelBtn", "取消绘制 (Esc)"))
					.IsEnabled_Lambda([this]() { return GetRailingTool() && GetRailingTool()->IsCurrentlyDrawing(); })
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationRailingTool* Tool = GetRailingTool()) Tool->CancelDrawing();
						return FReply::Handled();
					})
				]
			]

			// === RoofTool 屋顶快捷操作区 ===
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SVerticalBox)
				.Visibility_Lambda([this]() { return GetRoofTool() ? EVisibility::Visible : EVisibility::Collapsed; })
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 0.0f, 0.0f, 4.0f)
				[
					SNew(SWrapBox)
					.UseAllottedSize(true)
					.InnerSlotPadding(FVector2D(4.0f, 4.0f))
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text_Lambda([this]() { return (GetRoofTool() && GetRoofTool()->GetRoofType() == EWorldCreationRoofType::Gable) ? LOCTEXT("RoofGableOn", "● 双坡人字") : LOCTEXT("RoofGableOff", "双坡人字"); })
						.OnClicked_Lambda([this]() -> FReply { if (UWorldCreationRoofTool* T = GetRoofTool()) T->SetRoofType(EWorldCreationRoofType::Gable); return FReply::Handled(); })
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text_Lambda([this]() { return (GetRoofTool() && GetRoofTool()->GetRoofType() == EWorldCreationRoofType::Shed) ? LOCTEXT("RoofShedOn", "● 单坡") : LOCTEXT("RoofShedOff", "单坡"); })
						.OnClicked_Lambda([this]() -> FReply { if (UWorldCreationRoofTool* T = GetRoofTool()) T->SetRoofType(EWorldCreationRoofType::Shed); return FReply::Handled(); })
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text_Lambda([this]() { return (GetRoofTool() && GetRoofTool()->GetRoofType() == EWorldCreationRoofType::Hip) ? LOCTEXT("RoofHipOn", "● 四坡") : LOCTEXT("RoofHipOff", "四坡"); })
						.OnClicked_Lambda([this]() -> FReply { if (UWorldCreationRoofTool* T = GetRoofTool()) T->SetRoofType(EWorldCreationRoofType::Hip); return FReply::Handled(); })
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text_Lambda([this]() { return (GetRoofTool() && GetRoofTool()->GetRoofType() == EWorldCreationRoofType::FlatParapet) ? LOCTEXT("RoofFlatOn", "● 平顶女儿墙") : LOCTEXT("RoofFlatOff", "平顶女儿墙"); })
						.OnClicked_Lambda([this]() -> FReply { if (UWorldCreationRoofTool* T = GetRoofTool()) T->SetRoofType(EWorldCreationRoofType::FlatParapet); return FReply::Handled(); })
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SWrapBox)
					.UseAllottedSize(true)
					.InnerSlotPadding(FVector2D(4.0f, 4.0f))
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text_Lambda([this]() { return (GetRoofTool() && GetRoofTool()->GetDrawMode() == EWorldCreationRoofDrawMode::Rectangle) ? LOCTEXT("RoofModeRect", "模式: 矩形拉框") : LOCTEXT("RoofModePoly", "模式: 多边形"); })
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationRoofTool* T = GetRoofTool())
							{
								T->SetDrawMode(T->GetDrawMode() == EWorldCreationRoofDrawMode::Rectangle ? EWorldCreationRoofDrawMode::Polygon : EWorldCreationRoofDrawMode::Rectangle);
							}
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("RoofRot90Btn", "旋转坡向 +90°"))
						.OnClicked_Lambda([this]() -> FReply { if (UWorldCreationRoofTool* T = GetRoofTool()) T->RotateOrientationBy(90.0f); return FReply::Handled(); })
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("RoofGenFromWallsBtn", "闭合墙体一键生屋顶"))
						.OnClicked_Lambda([this]() -> FReply { if (UWorldCreationRoofTool* T = GetRoofTool()) T->GenerateRoofsFromClosedWalls(); return FReply::Handled(); })
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("RoofFitWallsBtn", "贴合本层下方山墙"))
						.OnClicked_Lambda([this]() -> FReply { if (UWorldCreationRoofTool* T = GetRoofTool()) T->FitWallsToActiveFloorRoofs(); return FReply::Handled(); })
					]
				]
			]

			// === ReferenceTool 快捷操作区 ===
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SWrapBox)
				.Visibility_Lambda([this]() { return GetReferenceTool() ? EVisibility::Visible : EVisibility::Collapsed; })
				.UseAllottedSize(true)
				.InnerSlotPadding(FVector2D(4.0f, 4.0f))
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("RefLoadBtn", "导入参考平面图..."))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationReferenceTool* Tool = GetReferenceTool()) Tool->LoadReferenceImage();
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text_Lambda([this]()
					{
						return (GetReferenceTool() && GetReferenceTool()->IsCalibrating())
							? LOCTEXT("RefCalibCancelBtn", "取消两点校准 (Esc)")
							: LOCTEXT("RefCalibBtn", "两点校准比例尺");
					})
					.ToolTipText(LOCTEXT("RefCalibTip", "点击图上已知长度的两点，按下方「目标实际长度」自动反算精准缩放"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationReferenceTool* Tool = GetReferenceTool())
						{
							if (Tool->IsCalibrating()) Tool->CancelCalibration();
							else Tool->BeginTwoPointCalibration();
						}
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("RefRotLBtn", "旋转 -90°"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationReferenceTool* Tool = GetReferenceTool()) Tool->RotateBy(-90.0f);
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("RefRotRBtn", "旋转 +90°"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationReferenceTool* Tool = GetReferenceTool()) Tool->RotateBy(90.0f);
						return FReply::Handled();
					})
				]
				+ SWrapBox::Slot()
				[
					SNew(SButton)
					.Text(LOCTEXT("RefClearBtn", "清除当前层参考图"))
					.OnClicked_Lambda([this]() -> FReply
					{
						if (UWorldCreationReferenceTool* Tool = GetReferenceTool()) Tool->ClearReferenceImage();
						return FReply::Handled();
					})
				]
			]
		];
}

void FWorldCreationEditorModeToolkit::GetToolPaletteNames(TArray<FName>& PaletteNames) const
{
	PaletteNames.Add(NAME_Default);
}

FName FWorldCreationEditorModeToolkit::GetToolkitFName() const
{
	return FName("WorldCreationEditorMode");
}

FText FWorldCreationEditorModeToolkit::GetBaseToolkitName() const
{
	return LOCTEXT("DisplayName", "World Creation");
}

#undef LOCTEXT_NAMESPACE
