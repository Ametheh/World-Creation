// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationEditorModeToolkit.h"
#include "Tools/WorldCreationSelectTool.h"
#include "Tools/WorldCreationWallTool.h"
#include "Tools/WorldCreationFloorTool.h"
#include "Tools/WorldCreationStairTool.h"
#include "Tools/WorldCreationRampTool.h"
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
						.Text(LOCTEXT("DoorPresetHeader", "门窗快捷预设"))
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
								if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->ApplyOpeningPreset(90, 210, 0);
								return FReply::Handled();
							})
						]
						+ SWrapBox::Slot()
						[
							SNew(SButton)
							.Text(LOCTEXT("PresetDoubleDoor", "双开门 180×220"))
							.OnClicked_Lambda([this]() -> FReply
							{
								if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->ApplyOpeningPreset(180, 220, 0);
								return FReply::Handled();
							})
						]
						+ SWrapBox::Slot()
						[
							SNew(SButton)
							.Text(LOCTEXT("PresetWindow", "标准窗 150×120"))
							.OnClicked_Lambda([this]() -> FReply
							{
								if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->ApplyOpeningPreset(150, 120, 90);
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
						.Text(LOCTEXT("BakeSelectedBtn", "烘焙选中 StaticMesh"))
						.IsEnabled_Lambda([this]() { return GetSelectTool() && GetSelectTool()->HasSelection(); })
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->BakeSelectedToStaticMesh(bReplaceOriginalOnBake);
							return FReply::Handled();
						})
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton)
						.Text(LOCTEXT("BakeAllBtn", "合并全部 StaticMesh"))
						.OnClicked_Lambda([this]() -> FReply
						{
							if (UWorldCreationSelectTool* Tool = GetSelectTool()) Tool->BakeAllToStaticMesh(bReplaceOriginalOnBake);
							return FReply::Handled();
						})
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 2.0f, 0.0f, 0.0f)
				[
					SNew(SCheckBox)
					.IsChecked_Lambda([this]() { return bReplaceOriginalOnBake ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
					.OnCheckStateChanged_Lambda([this](ECheckBoxState NewState) { bReplaceOriginalOnBake = (NewState == ECheckBoxState::Checked); })
					[
						SNew(STextBlock).Text(LOCTEXT("ReplaceAfterBakeText", "烘焙后替换为 StaticMeshActor（可 Ctrl+Z 撤回）"))
					]
				]
			]

			// === WallTool 快捷操作区 ===
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SWrapBox)
				.Visibility_Lambda([this]() { return GetWallTool() ? EVisibility::Visible : EVisibility::Collapsed; })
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
					.Text(LOCTEXT("FloorCloseBtn", "闭合生成楼板 (Enter)"))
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
			]

			// === StairTool / RampTool 快捷提示区 ===
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SHorizontalBox)
				.Visibility_Lambda([this]() { return (GetStairTool() || GetRampTool()) ? EVisibility::Visible : EVisibility::Collapsed; })
				+ SHorizontalBox::Slot()
				.FillWidth(1.0f)
				.VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("StairRampHint", "按住左键拖动生成，Esc 取消，Ctrl+Z 撤回"))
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
					.Text(LOCTEXT("RefClearBtn", "清除参考图"))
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
