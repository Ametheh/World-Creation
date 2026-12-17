// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "Tools/UEdMode.h"
#include "WorldCreationWallActor.h"
#include "WorldCreationStairActor.h"
#include "WorldCreationBlockActor.h"
#include "WorldCreationRoofActor.h"
#include "WorldCreationEditorSettings.h"
#include "WorldCreationEditorMode.generated.h"

class IToolsContextRenderAPI;

UCLASS()
class WORLDCREATIONEDITOR_API UWorldCreationEditorMode : public UEdMode
{
	GENERATED_BODY()

public:
	const static FEditorModeID EM_WorldCreationEditorModeId;

	// 工具名称常量（按工具栏顺序）
	static FString SelectToolName;      // 选择编辑工具
	static FString WallToolName;        // 绘制墙体
	static FString FloorToolName;       // 绘制楼板
	static FString StairToolName;       // 绘制楼梯
	static FString RampToolName;        // 绘制斜坡
	static FString BlockToolName;       // 放置柱/过梁/掩体
	static FString RailingToolName;     // 绘制护栏
	static FString RoofToolName;        // 绘制屋顶
	static FString ReferenceToolName;   // 参考图像

	UWorldCreationEditorMode();
	virtual ~UWorldCreationEditorMode();

	virtual void Enter() override;
	virtual void Exit() override;
	virtual void ActorSelectionChangeNotify() override;
	virtual void CreateToolkit() override;
	virtual void BindCommands() override;
	virtual EEditAction::Type GetActionEditDelete() override;
	virtual bool ProcessEditDelete() override;
	virtual TMap<FName, TArray<TSharedPtr<FUICommandInfo>>> GetModeCommands() const override;

	// === 多层工作平面（WorkPlane）与楼层管理 ===
	int32 ActiveFloorLevel = 0;         // 0 = 1F, 1 = 2F, -1 = B1
	float StoryHeight = 300.0f;         // 标准层高 (cm)
	bool bLockToWorkPlane = true;       // 开启后绘制点严格落在当前楼层水平工作平面
	bool bShowWorkPlaneGrid = true;     // 在视口绘制当前楼层虚拟参考网格
	bool bIsolateActiveFloor = false;   // 仅显示当前楼层
	bool bHideUpperFloors = false;      // 隐藏高于当前楼层的构件（剖切视角）
	bool bAutoOrganizeOutliner = true;  // 自动按 WorldCreation/<楼层>/<类型> 归档 Outliner 目录
	bool bAutoApplyWhiteboxPalette = false; // 自动为新建构件套用白盒刻度材质方案

	float GetActiveWorkPlaneZ() const { return static_cast<float>(ActiveFloorLevel) * StoryHeight; }
	FString GetActiveFloorDisplayName() const;
	static FString GetFloorDisplayName(int32 FloorLevel);
	void SetActiveFloorLevel(int32 NewLevel);
	void StepFloorLevel(int32 Delta);
	void SetStoryHeight(float NewHeight);
	void SetIsolateActiveFloor(bool bIsolate);
	void SetHideUpperFloors(bool bHideUpper);
	void ApplyFloorVisibilityFilter();
	void RestoreAllActorVisibility();

	/** 整层一键复制（FloorDelta = +1 复制到上层，-1 复制到下层），返回新生成构件数量 */
	int32 DuplicateActiveFloor(int32 FloorDelta, bool bSwitchToTargetFloor = true);

	/** 克隆任意 WorldCreation 建筑构件（供 Ctrl+D、阵列与整层复制复用） */
	static AActor* CloneBuildActor(
		UWorld* World,
		AActor* SourceActor,
		const FVector& Offset,
		int32 TargetFloorLevel,
		const UWorldCreationEditorMode* Mode = nullptr);

	/** World Outliner 目录自动归档 */
	static FName ComputeActorFolderPath(const AActor* Actor);
	void AssignWorldCreationFolder(AActor* Actor) const;
	int32 OrganizeAllOutlinerFolders();

	/** 配置持久化（EditorPerProjectUserSettings） */
	void LoadSettingsFromConfig();
	void SaveSettingsToConfig();

	/** 一键生成并应用白盒刻度材质包到默认槽位（可选同步到当前关卡无材质构件） */
	bool GenerateAndApplyWhiteboxMaterialPalette(bool bApplyToExistingLevel, FString* OutStatusMsg = nullptr);

	/** 在视口渲染当前工作平面参考网格（供各交互工具 Render() 调用） */
	void RenderWorkPlaneGrid(IToolsContextRenderAPI* RenderAPI) const;

	/** 读取建筑 Actor 的楼层索引 */
	static int32 GetActorFloorLevel(const AActor* Actor, bool& bOutIsBuildActor);

	/** 重新构建任意 WorldCreation 建筑构件的程序化网格（批量/抑制重建后的统一入口） */
	static void RebuildBuildActorMesh(AActor* Actor);

	/** 快捷键统一分发接口 */
	void HandleConfirmAction();
	void HandleCancelAction();
	void HandleUndoLastStepAction();
	void HandleDeleteAction();
	void HandleDuplicateAction();

	// 持久化的墙体参数
	int32 SavedWallDrawMode = 0;
	bool SavedWallRectAutoFloor = true;
	int32 SavedWallArcSegments = 16;
	int32 SavedWallHeight = 300;
	int32 SavedWallThickness = 20;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> SavedWallMaterial = nullptr;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> SavedWallOuterMaterial = nullptr;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> SavedWallInnerMaterial = nullptr;
	int32 SavedCloseThreshold = 50;
	bool SavedEnableAngleSnap = false;
	int32 SavedSnapAngle = 15;
	bool SavedEnableLengthSnap = false;
	int32 SavedSnapLength = 100;
	bool SavedShowAnchors = false;

	// 持久化的选择工具参数
	bool SavedSelectEnableLengthSnap = false;
	int32 SavedSelectSnapLength = 100;
	bool SavedSelectShowAnchors = true;
	bool SavedSelectDoorMode = false;
	int32 SavedSelectOpeningWidth = 90;
	int32 SavedSelectOpeningHeight = 210;
	int32 SavedSelectOpeningZOffset = 0;
	EWallOpeningShape SavedSelectOpeningShape = EWallOpeningShape::Rectangle;
	int32 SavedSelectOpeningArchSegments = 12;
	bool SavedSelectOpeningGenerateFrame = false;
	int32 SavedSelectOpeningFrameThickness = 6;
	int32 SavedSelectOpeningFrameDepthOffset = 3;
	EWallOpeningFillType SavedSelectOpeningFillType = EWallOpeningFillType::None;
	int32 SavedSelectOpeningDoorOpenAngle = 45;
	bool SavedSelectOpeningFlipDoorSwing = false;
	bool SavedSelectOpeningFillHasCollision = false;

	// 持久化的楼板工具参数
	int32 SavedFloorThickness = 20;
	int32 SavedFloorHeight = 0;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> SavedFloorMaterial = nullptr;
	bool SavedFloorGridSnap = true;
	int32 SavedFloorGridSize = 10;
	bool SavedFloorSnapToWallTops = true;
	int32 SavedFloorSnapThreshold = 30;

	// 持久化的参考图参数（含按楼层绑定）
	FString SavedReferenceImagePath;
	bool SavedShowReferenceImage = false;
	int32 SavedReferenceImageScale = 500;
	int32 SavedReferenceImageOpacity = 100;
	int32 SavedReferenceImageOffsetX = 0;
	int32 SavedReferenceImageOffsetY = 0;
	float SavedReferenceImageYaw = 0.0f;
	int32 SavedReferenceImageHeight = 0;
	TMap<int32, FWorldCreationFloorPlanBinding> ReferenceFloorBindings;

	// 持久化的楼梯工具参数
	EWorldCreationStairShape SavedStairShape = EWorldCreationStairShape::Straight;
	EWorldCreationStairStyle SavedStairStyle = EWorldCreationStairStyle::Solid;
	int32 SavedStairSlabThickness = 18;
	bool SavedStairTurnRight = true;
	int32 SavedStairLandingDepth = 120;
	int32 SavedStairWellGap = 30;
	int32 SavedStairInnerRadius = 25;
	int32 SavedStairSweepAngle = 270;
	bool SavedStairClockwise = true;
	int32 SavedStairWidth = 120;
	int32 SavedStairHeight = 150;
	int32 SavedStepCount = 10;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> SavedStairMaterial = nullptr;
	bool SavedStairEnableAngleSnap = false;
	int32 SavedStairSnapAngle = 15;
	bool SavedStairEnableLengthSnap = false;
	int32 SavedStairSnapLength = 100;
	bool SavedStairShowAnchors = false;

	// 持久化的斜坡工具参数
	int32 SavedRampWidth = 100;
	int32 SavedRampStartHeight = 0;
	int32 SavedRampEndHeight = 100;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> SavedRampMaterial = nullptr;
	bool SavedRampEnableAngleSnap = false;
	int32 SavedRampSnapAngle = 15;
	bool SavedRampEnableLengthSnap = false;
	int32 SavedRampSnapLength = 100;
	bool SavedRampShowAnchors = false;

	// 持久化的柱/过梁/掩体工具参数
	EWorldCreationBlockShape SavedBlockShape = EWorldCreationBlockShape::SquareColumn;
	bool SavedBlockAutoFitStoryHeight = true;
	int32 SavedBlockWidth = 40;
	int32 SavedBlockDepth = 40;
	int32 SavedBlockHeight = 300;
	int32 SavedBlockZOffset = 0;
	int32 SavedBlockYaw = 0;
	int32 SavedBlockCylinderSides = 16;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> SavedBlockMaterial = nullptr;
	bool SavedBlockGridSnap = true;
	int32 SavedBlockGridSize = 20;
	bool SavedBlockShowAnchors = true;

	// 持久化的护栏工具参数
	int32 SavedRailingHeight = 105;
	int32 SavedRailingPostSpacing = 120;
	int32 SavedRailingHandrailWidth = 8;
	int32 SavedRailingPostSize = 6;
	bool SavedRailingMiddleRail = true;
	bool SavedRailingBottomRail = false;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> SavedRailingMaterial = nullptr;
	bool SavedRailingContinuous = true;
	bool SavedRailingEnableAngleSnap = false;
	int32 SavedRailingSnapAngle = 15;
	bool SavedRailingEnableLengthSnap = false;
	int32 SavedRailingSnapLength = 50;
	bool SavedRailingShowAnchors = true;

	// 持久化的屋顶工具参数
	int32 SavedRoofDrawMode = 0;
	EWorldCreationRoofType SavedRoofType = EWorldCreationRoofType::Gable;
	int32 SavedRoofPitchAngle = 30;
	int32 SavedRoofOrientationYaw = 0;
	int32 SavedRoofOverhang = 40;
	int32 SavedRoofThickness = 20;
	int32 SavedRoofParapetHeight = 100;
	int32 SavedRoofParapetThickness = 20;
	bool SavedRoofAutoFitWalls = true;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> SavedRoofMaterial = nullptr;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> SavedRoofFasciaMaterial = nullptr;
};
