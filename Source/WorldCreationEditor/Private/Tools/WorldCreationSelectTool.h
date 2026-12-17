// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "InteractiveToolBuilder.h"
#include "BaseTools/ClickDragTool.h"
#include "BaseBehaviors/BehaviorTargetInterfaces.h"
#include "WorldCreationWallActor.h"
#include "WorldCreationStairActor.h"
#include "WorldCreationRampActor.h"
#include "WorldCreationFloorActor.h"
#include "WorldCreationBlockActor.h"
#include "WorldCreationRailingActor.h"
#include "WorldCreationRoofActor.h"
#include "WorldCreationMeshBaker.h"
#include "WorldCreationSelectTool.generated.h"

class UWorldCreationEditorMode;
class UCombinedTransformGizmo;
class UTransformProxy;

/**
 * 选中构件类型枚举
 */
UENUM()
enum class EBuildActorType : uint8
{
	None,
	Wall,
	Stair,
	Ramp,
	Floor,
	Block,
	Railing,
	Roof
};

/**
 * 选择工具属性集（按选中类型动态显示/隐藏对应参数分类）
 */
UCLASS(Transient)
class WORLDCREATIONEDITOR_API UWorldCreationSelectToolProperties : public UInteractiveToolPropertySet
{
	GENERATED_BODY()

public:
	UWorldCreationSelectToolProperties();

	// === 隐藏状态位：用于 EditConditionHides 动态控制属性可见性 ===
	UPROPERTY()
	bool bHasWallSelected = false;

	UPROPERTY()
	bool bHasStairSelected = false;

	UPROPERTY()
	bool bHasRampSelected = false;

	UPROPERTY()
	bool bHasFloorSelected = false;

	UPROPERTY()
	bool bHasBlockSelected = false;

	UPROPERTY()
	bool bHasRailingSelected = false;

	UPROPERTY()
	bool bHasRoofSelected = false;

	UPROPERTY()
	bool bHasAnySelected = false;

	UPROPERTY()
	bool bSelectedWallIsCurved = false;

	// === 基础交互设置 ===
	UPROPERTY(EditAnywhere, Category = "交互与吸附", meta = (DisplayName = "显示共享锚点"))
	bool bShowAnchors = true;

	UPROPERTY(EditAnywhere, Category = "交互与吸附", meta = (DisplayName = "锚点捕捉半径", UIMin = "10", UIMax = "200"))
	int32 CloseThreshold = 50;

	UPROPERTY(EditAnywhere, Category = "交互与吸附", meta = (DisplayName = "启用长度吸附"))
	bool bEnableLengthSnap = false;

	UPROPERTY(EditAnywhere, Category = "交互与吸附", meta = (DisplayName = "吸附步长 (cm)", EditCondition = "bEnableLengthSnap", UIMin = "10", UIMax = "1000"))
	int32 SnapLength = 100;

	// === 门洞模式 ===
	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "启用门洞模式"))
	bool bDoorMode = false;

	UPROPERTY(VisibleAnywhere, Category = "门洞模式", meta = (DisplayName = "选中门洞索引", EditCondition = "bDoorMode", EditConditionHides))
	int32 SelectedOpeningIndex = -1;

	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "洞口形状", EditCondition = "bDoorMode", EditConditionHides))
	EWallOpeningShape OpeningShape = EWallOpeningShape::Rectangle;

	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "拱形分段数", EditCondition = "bDoorMode", EditConditionHides, UIMin = "4", UIMax = "32"))
	int32 OpeningArchSegments = 12;

	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "门洞宽度", EditCondition = "bDoorMode", EditConditionHides, UIMin = "10", UIMax = "400"))
	int32 OpeningWidth = 90;

	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "门洞高度", EditCondition = "bDoorMode", EditConditionHides, UIMin = "10", UIMax = "400"))
	int32 OpeningHeight = 210;

	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "门洞离地高度", EditCondition = "bDoorMode", EditConditionHides, UIMin = "0", UIMax = "300"))
	int32 OpeningZOffset = 0;

	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "生成门窗框", EditCondition = "bDoorMode", EditConditionHides))
	bool bOpeningGenerateFrame = false;

	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "边框厚度 (cm)", EditCondition = "bDoorMode && bOpeningGenerateFrame", EditConditionHides, UIMin = "2", UIMax = "25"))
	int32 OpeningFrameThickness = 6;

	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "边框凸出深度 (cm)", EditCondition = "bDoorMode && bOpeningGenerateFrame", EditConditionHides, UIMin = "0", UIMax = "15"))
	int32 OpeningFrameDepthOffset = 3;

	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "占位填充", EditCondition = "bDoorMode", EditConditionHides))
	EWallOpeningFillType OpeningFillType = EWallOpeningFillType::None;

	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "门扇开启角", EditCondition = "bDoorMode && OpeningFillType == EWallOpeningFillType::DoorLeaf", EditConditionHides, UIMin = "0", UIMax = "135"))
	int32 OpeningDoorOpenAngle = 45;

	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "翻转开门朝向", EditCondition = "bDoorMode && OpeningFillType == EWallOpeningFillType::DoorLeaf", EditConditionHides))
	bool bOpeningFlipDoorSwing = false;

	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "占位体碰撞", EditCondition = "bDoorMode && OpeningFillType != EWallOpeningFillType::None", EditConditionHides))
	bool bOpeningFillHasCollision = false;

	// === 墙体参数（仅选中墙体时显示，多选时批量生效） ===
	UPROPERTY(EditAnywhere, Category = "选中墙体", meta = (DisplayName = "墙体高度", EditCondition = "bHasWallSelected", EditConditionHides, UIMin = "10", UIMax = "1000"))
	int32 WallHeight = 300;

	UPROPERTY(EditAnywhere, Category = "选中墙体", meta = (DisplayName = "墙体厚度", EditCondition = "bHasWallSelected", EditConditionHides, UIMin = "1", UIMax = "500"))
	int32 WallThickness = 20;

	UPROPERTY(EditAnywhere, Category = "选中墙体", meta = (DisplayName = "默认墙体材质", EditCondition = "bHasWallSelected", EditConditionHides))
	TObjectPtr<UMaterialInterface> WallMaterial = nullptr;

	UPROPERTY(EditAnywhere, Category = "选中墙体", meta = (DisplayName = "外墙面材质 (+Y)", EditCondition = "bHasWallSelected", EditConditionHides))
	TObjectPtr<UMaterialInterface> WallOuterMaterial = nullptr;

	UPROPERTY(EditAnywhere, Category = "选中墙体", meta = (DisplayName = "内墙面材质 (-Y)", EditCondition = "bHasWallSelected", EditConditionHides))
	TObjectPtr<UMaterialInterface> WallInnerMaterial = nullptr;

	UPROPERTY(EditAnywhere, Category = "选中墙体", meta = (DisplayName = "门窗框材质", EditCondition = "bHasWallSelected", EditConditionHides))
	TObjectPtr<UMaterialInterface> WallFrameMaterial = nullptr;

	UPROPERTY(EditAnywhere, Category = "选中墙体", meta = (DisplayName = "门扇/玻璃材质", EditCondition = "bHasWallSelected", EditConditionHides))
	TObjectPtr<UMaterialInterface> WallLeafMaterial = nullptr;

	UPROPERTY(EditAnywhere, Category = "选中墙体", meta = (DisplayName = "启用弧形墙", EditCondition = "bHasWallSelected", EditConditionHides))
	bool bWallIsCurved = false;

	UPROPERTY(EditAnywhere, Category = "选中墙体", meta = (DisplayName = "弧高偏移 (cm)", EditCondition = "bHasWallSelected && bWallIsCurved", EditConditionHides, UIMin = "-1000", UIMax = "1000"))
	int32 WallCurveArcOffset = 0;

	UPROPERTY(EditAnywhere, Category = "选中墙体", meta = (DisplayName = "弧形分段数", EditCondition = "bHasWallSelected && bWallIsCurved", EditConditionHides, UIMin = "4", UIMax = "64"))
	int32 WallArcSegments = 16;

	UPROPERTY(EditAnywhere, Category = "选中墙体", meta = (DisplayName = "墙顶轮廓", EditCondition = "bHasWallSelected", EditConditionHides))
	EWallTopProfile WallTopProfile = EWallTopProfile::Flat;

	UPROPERTY(EditAnywhere, Category = "选中墙体", meta = (DisplayName = "终点高度 (cm)", EditCondition = "bHasWallSelected && WallTopProfile != EWallTopProfile::Flat", EditConditionHides, UIMin = "10", UIMax = "1200"))
	int32 WallEndHeight = 300;

	UPROPERTY(EditAnywhere, Category = "选中墙体", meta = (DisplayName = "山墙顶点位置比", EditCondition = "bHasWallSelected && WallTopProfile == EWallTopProfile::GablePeak", EditConditionHides, UIMin = "0.05", UIMax = "0.95"))
	float WallPeakOffsetRatio = 0.5f;

	UPROPERTY(EditAnywhere, Category = "选中墙体", meta = (DisplayName = "山墙顶点高度 (cm)", EditCondition = "bHasWallSelected && WallTopProfile == EWallTopProfile::GablePeak", EditConditionHides, UIMin = "10", UIMax = "1500"))
	int32 WallPeakHeight = 450;

	UPROPERTY(VisibleAnywhere, Category = "选中墙体", meta = (DisplayName = "墙体长度/弧长 (cm)", EditCondition = "bHasWallSelected", EditConditionHides))
	float WallLength = 0.0f;

	// === 选中楼梯参数 ===
	UPROPERTY(EditAnywhere, Category = "选中楼梯", meta = (DisplayName = "楼梯形态", EditCondition = "bHasStairSelected", EditConditionHides))
	EWorldCreationStairShape StairShape = EWorldCreationStairShape::Straight;

	UPROPERTY(EditAnywhere, Category = "选中楼梯", meta = (DisplayName = "底板样式", EditCondition = "bHasStairSelected", EditConditionHides))
	EWorldCreationStairStyle StairStyle = EWorldCreationStairStyle::Solid;

	UPROPERTY(EditAnywhere, Category = "选中楼梯", meta = (DisplayName = "悬挑板厚 (cm)", EditCondition = "bHasStairSelected && StairStyle == EWorldCreationStairStyle::OpenSlab", EditConditionHides, UIMin = "6", UIMax = "60"))
	int32 StairSlabThickness = 18;

	UPROPERTY(EditAnywhere, Category = "选中楼梯", meta = (DisplayName = "向右转折 (+Y)", EditCondition = "bHasStairSelected && (StairShape == EWorldCreationStairShape::LShape || StairShape == EWorldCreationStairShape::UShape)", EditConditionHides))
	bool bStairTurnRight = true;

	UPROPERTY(EditAnywhere, Category = "选中楼梯", meta = (DisplayName = "休息平台进深 (cm)", EditCondition = "bHasStairSelected && (StairShape == EWorldCreationStairShape::LShape || StairShape == EWorldCreationStairShape::UShape)", EditConditionHides, UIMin = "60", UIMax = "300"))
	int32 StairLandingDepth = 120;

	UPROPERTY(EditAnywhere, Category = "选中楼梯", meta = (DisplayName = "U型梯井间距 (cm)", EditCondition = "bHasStairSelected && StairShape == EWorldCreationStairShape::UShape", EditConditionHides, UIMin = "0", UIMax = "200"))
	int32 StairWellGap = 30;

	UPROPERTY(EditAnywhere, Category = "选中楼梯", meta = (DisplayName = "旋转外半径 (cm)", EditCondition = "bHasStairSelected && StairShape == EWorldCreationStairShape::Spiral", EditConditionHides, UIMin = "60", UIMax = "500"))
	int32 StairOuterRadius = 150;

	UPROPERTY(EditAnywhere, Category = "选中楼梯", meta = (DisplayName = "旋转总角 (°)", EditCondition = "bHasStairSelected && StairShape == EWorldCreationStairShape::Spiral", EditConditionHides, UIMin = "90", UIMax = "720"))
	int32 StairSweepAngle = 270;

	UPROPERTY(EditAnywhere, Category = "选中楼梯", meta = (DisplayName = "楼梯宽度", EditCondition = "bHasStairSelected", EditConditionHides, UIMin = "10", UIMax = "1000"))
	int32 StairWidth = 120;

	UPROPERTY(EditAnywhere, Category = "选中楼梯", meta = (DisplayName = "楼梯高度", EditCondition = "bHasStairSelected", EditConditionHides, UIMin = "10", UIMax = "500"))
	int32 StairHeight = 150;

	UPROPERTY(EditAnywhere, Category = "选中楼梯", meta = (DisplayName = "台阶数", EditCondition = "bHasStairSelected", EditConditionHides, UIMin = "1", UIMax = "50"))
	int32 StepCount = 10;

	UPROPERTY(EditAnywhere, Category = "选中楼梯", meta = (DisplayName = "楼梯材质", EditCondition = "bHasStairSelected", EditConditionHides))
	TObjectPtr<UMaterialInterface> StairMaterial = nullptr;

	// === 选中斜坡参数 ===
	UPROPERTY(EditAnywhere, Category = "选中坡道", meta = (DisplayName = "坡道宽度", EditCondition = "bHasRampSelected", EditConditionHides, UIMin = "10", UIMax = "1000"))
	int32 RampWidth = 100;

	UPROPERTY(EditAnywhere, Category = "选中坡道", meta = (DisplayName = "起始高度", EditCondition = "bHasRampSelected", EditConditionHides, UIMin = "-500", UIMax = "500"))
	int32 RampStartHeight = 0;

	UPROPERTY(EditAnywhere, Category = "选中坡道", meta = (DisplayName = "终止高度", EditCondition = "bHasRampSelected", EditConditionHides, UIMin = "-500", UIMax = "500"))
	int32 RampEndHeight = 100;

	UPROPERTY(EditAnywhere, Category = "选中坡道", meta = (DisplayName = "坡道材质", EditCondition = "bHasRampSelected", EditConditionHides))
	TObjectPtr<UMaterialInterface> RampMaterial = nullptr;

	// === 选中楼板参数 ===
	UPROPERTY(EditAnywhere, Category = "选中楼板", meta = (DisplayName = "楼板厚度", EditCondition = "bHasFloorSelected", EditConditionHides, UIMin = "1", UIMax = "200"))
	int32 FloorThickness = 20;

	UPROPERTY(EditAnywhere, Category = "选中楼板", meta = (DisplayName = "楼板高度", EditCondition = "bHasFloorSelected", EditConditionHides, UIMin = "-1000", UIMax = "5000"))
	int32 FloorHeight = 0;

	UPROPERTY(EditAnywhere, Category = "选中楼板", meta = (DisplayName = "楼板材质", EditCondition = "bHasFloorSelected", EditConditionHides))
	TObjectPtr<UMaterialInterface> FloorMaterial = nullptr;

	// === 选中柱/过梁/掩体参数 ===
	UPROPERTY(EditAnywhere, Category = "选中柱/掩体", meta = (DisplayName = "构件类型", EditCondition = "bHasBlockSelected", EditConditionHides))
	EWorldCreationBlockShape BlockShape = EWorldCreationBlockShape::SquareColumn;

	UPROPERTY(EditAnywhere, Category = "选中柱/掩体", meta = (DisplayName = "长度/宽度 X (cm)", EditCondition = "bHasBlockSelected", EditConditionHides, UIMin = "5", UIMax = "1000"))
	int32 BlockWidth = 40;

	UPROPERTY(EditAnywhere, Category = "选中柱/掩体", meta = (DisplayName = "深度/厚度 Y (cm)", EditCondition = "bHasBlockSelected", EditConditionHides, UIMin = "5", UIMax = "1000"))
	int32 BlockDepth = 40;

	UPROPERTY(EditAnywhere, Category = "选中柱/掩体", meta = (DisplayName = "高度 Z (cm)", EditCondition = "bHasBlockSelected", EditConditionHides, UIMin = "5", UIMax = "1000"))
	int32 BlockHeight = 300;

	UPROPERTY(EditAnywhere, Category = "选中柱/掩体", meta = (DisplayName = "离地偏移 (cm)", EditCondition = "bHasBlockSelected", EditConditionHides, UIMin = "-500", UIMax = "1000"))
	int32 BlockZOffset = 0;

	UPROPERTY(EditAnywhere, Category = "选中柱/掩体", meta = (DisplayName = "圆柱分段数", EditCondition = "bHasBlockSelected", EditConditionHides, UIMin = "6", UIMax = "64"))
	int32 BlockCylinderSides = 16;

	UPROPERTY(EditAnywhere, Category = "选中柱/掩体", meta = (DisplayName = "材质", EditCondition = "bHasBlockSelected", EditConditionHides))
	TObjectPtr<UMaterialInterface> BlockMaterial = nullptr;

	// === 选中护栏参数 ===
	UPROPERTY(EditAnywhere, Category = "选中护栏", meta = (DisplayName = "护栏高度 (cm)", EditCondition = "bHasRailingSelected", EditConditionHides, UIMin = "20", UIMax = "250"))
	int32 RailingHeight = 105;

	UPROPERTY(EditAnywhere, Category = "选中护栏", meta = (DisplayName = "立柱间距 (cm)", EditCondition = "bHasRailingSelected", EditConditionHides, UIMin = "20", UIMax = "400"))
	int32 RailingPostSpacing = 120;

	UPROPERTY(EditAnywhere, Category = "选中护栏", meta = (DisplayName = "扶手宽度 (cm)", EditCondition = "bHasRailingSelected", EditConditionHides, UIMin = "2", UIMax = "30"))
	int32 RailingHandrailWidth = 8;

	UPROPERTY(EditAnywhere, Category = "选中护栏", meta = (DisplayName = "包含中横杆", EditCondition = "bHasRailingSelected", EditConditionHides))
	bool bRailingMiddleRail = true;

	UPROPERTY(EditAnywhere, Category = "选中护栏", meta = (DisplayName = "包含下横杆", EditCondition = "bHasRailingSelected", EditConditionHides))
	bool bRailingBottomRail = false;

	UPROPERTY(EditAnywhere, Category = "选中护栏", meta = (DisplayName = "护栏材质", EditCondition = "bHasRailingSelected", EditConditionHides))
	TObjectPtr<UMaterialInterface> RailingMaterial = nullptr;

	// === 选中屋顶参数 ===
	UPROPERTY(EditAnywhere, Category = "选中屋顶", meta = (DisplayName = "屋顶类型", EditCondition = "bHasRoofSelected", EditConditionHides))
	EWorldCreationRoofType RoofType = EWorldCreationRoofType::Gable;

	UPROPERTY(EditAnywhere, Category = "选中屋顶", meta = (DisplayName = "基准高度 Z (cm)", EditCondition = "bHasRoofSelected", EditConditionHides))
	int32 RoofBaseZ = 300;

	UPROPERTY(EditAnywhere, Category = "选中屋顶", meta = (DisplayName = "坡度角 (°)", EditCondition = "bHasRoofSelected && RoofType != EWorldCreationRoofType::FlatParapet", EditConditionHides, UIMin = "5", UIMax = "65"))
	int32 RoofPitchAngle = 30;

	UPROPERTY(EditAnywhere, Category = "选中屋顶", meta = (DisplayName = "朝向角 Yaw (°)", EditCondition = "bHasRoofSelected", EditConditionHides, UIMin = "-180", UIMax = "180"))
	int32 RoofOrientationYaw = 0;

	UPROPERTY(EditAnywhere, Category = "选中屋顶", meta = (DisplayName = "挑檐宽度 (cm)", EditCondition = "bHasRoofSelected", EditConditionHides, UIMin = "0", UIMax = "200"))
	int32 RoofOverhang = 40;

	UPROPERTY(EditAnywhere, Category = "选中屋顶", meta = (DisplayName = "屋面厚度 (cm)", EditCondition = "bHasRoofSelected", EditConditionHides, UIMin = "5", UIMax = "100"))
	int32 RoofThickness = 20;

	UPROPERTY(EditAnywhere, Category = "选中屋顶", meta = (DisplayName = "女儿墙高度 (cm)", EditCondition = "bHasRoofSelected && RoofType == EWorldCreationRoofType::FlatParapet", EditConditionHides, UIMin = "10", UIMax = "300"))
	int32 RoofParapetHeight = 100;

	UPROPERTY(EditAnywhere, Category = "选中屋顶", meta = (DisplayName = "屋面材质", EditCondition = "bHasRoofSelected", EditConditionHides))
	TObjectPtr<UMaterialInterface> RoofMaterial = nullptr;

	UPROPERTY(EditAnywhere, Category = "选中屋顶", meta = (DisplayName = "檐口/底板材质", EditCondition = "bHasRoofSelected", EditConditionHides))
	TObjectPtr<UMaterialInterface> RoofFasciaMaterial = nullptr;

	// === 阵列复制参数 ===
	UPROPERTY(EditAnywhere, Category = "阵列复制", meta = (DisplayName = "副本数量", EditCondition = "bHasAnySelected", EditConditionHides, UIMin = "1", UIMax = "50"))
	int32 ArrayCopyCount = 3;

	UPROPERTY(EditAnywhere, Category = "阵列复制", meta = (DisplayName = "步进偏移 X (cm)", EditCondition = "bHasAnySelected", EditConditionHides))
	int32 ArrayOffsetX = 200;

	UPROPERTY(EditAnywhere, Category = "阵列复制", meta = (DisplayName = "步进偏移 Y (cm)", EditCondition = "bHasAnySelected", EditConditionHides))
	int32 ArrayOffsetY = 0;

	UPROPERTY(EditAnywhere, Category = "阵列复制", meta = (DisplayName = "步进偏移 Z (cm)", EditCondition = "bHasAnySelected", EditConditionHides))
	int32 ArrayOffsetZ = 0;

	// === 信息 ===
	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "选中构件"))
	FString SelectedBuildName = TEXT("无");

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "选中数量"))
	int32 SelectedCount = 0;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "状态提示"))
	FString StatusText = TEXT("点击选中（Shift 多选 / Delete 删除 / Ctrl+Z 撤回）");
};

/**
 * 选择工具构建器
 */
UCLASS()
class WORLDCREATIONEDITOR_API UWorldCreationSelectToolBuilder : public UInteractiveToolBuilder
{
	GENERATED_BODY()

public:
	void SetParentMode(UWorldCreationEditorMode* InMode) { ParentMode = InMode; }
	virtual bool CanBuildTool(const FToolBuilderState& SceneState) const override { return true; }
	virtual UInteractiveTool* BuildTool(const FToolBuilderState& SceneState) const override;

	UWorldCreationEditorMode* ParentMode = nullptr;
};

/**
 * 选择与编辑工具 — 支持多选批改、楼板顶点增删改、锚点拖拽、Gizmo 变换、门洞编辑与烘焙
 */
UCLASS()
class WORLDCREATIONEDITOR_API UWorldCreationSelectTool : public UInteractiveTool, public IClickDragBehaviorTarget, public IMouseWheelBehaviorTarget
{
	GENERATED_BODY()

public:
	virtual void SetWorld(UWorld* World);
	void SetParentMode(UWorldCreationEditorMode* InMode);

	virtual void Setup() override;
	virtual void Shutdown(EToolShutdownType ShutdownType) override;
	virtual void Render(IToolsContextRenderAPI* RenderAPI) override;
	virtual void DrawHUD(FCanvas* Canvas, IToolsContextRenderAPI* RenderAPI) override;
	virtual void OnPropertyModified(UObject* PropertySet, FProperty* Property) override;

	virtual FInputRayHit CanBeginClickDragSequence(const FInputDeviceRay& PressPos) override;
	virtual void OnClickPress(const FInputDeviceRay& PressPos) override;
	virtual void OnClickDrag(const FInputDeviceRay& DragPos) override;
	virtual void OnClickRelease(const FInputDeviceRay& ReleasePos) override;
	virtual void OnTerminateDragSequence() override;

	// IMouseWheelBehaviorTarget
	virtual FInputRayHit ShouldRespondToMouseWheel(const FInputDeviceRay& CurrentPos) override;
	virtual void OnMouseWheelScrollUp(const FInputDeviceRay& CurrentPos) override;
	virtual void OnMouseWheelScrollDown(const FInputDeviceRay& CurrentPos) override;

	/** 按固定步长调整选中墙体/楼梯的宽度（墙厚 / 梯宽）或高度 */
	void AdjustWidth(int32 Direction);
	void AdjustHeight(int32 Direction);

	// === 供 Slate 面板与快捷键调用的公共操作接口 ===
	bool DeleteSelected();
	void ClearSelection();
	void SelectAllOnActiveFloor();
	void SelectByTypeOnActiveFloor(EBuildActorType TargetType);
	bool DuplicateSelected(const FVector& Offset = FVector(50.0f, 50.0f, 0.0f));
	int32 ArrayDuplicateSelected();
	bool FlipSelectedWallsFacing();
	void HandleBackspaceAction();
	void ApplyOpeningPreset(
		int32 Width,
		int32 Height,
		int32 ZOffset,
		EWallOpeningShape Shape = EWallOpeningShape::Rectangle,
		bool bGenerateFrame = false,
		EWallOpeningFillType FillType = EWallOpeningFillType::None);
	bool DeleteSelectedOpening();
	bool BakeSelectedToStaticMesh(bool bReplaceOriginal, EWorldCreationBakeGrouping Grouping = EWorldCreationBakeGrouping::SingleMerged, bool bEnableNanite = false);
	bool BakeAllToStaticMesh(bool bReplaceOriginal, EWorldCreationBakeGrouping Grouping = EWorldCreationBakeGrouping::SingleMerged, bool bEnableNanite = false);

	// === Phase 3 & 4 & v1.3 建筑联动与 Prefab / 体检操作 ===
	void GenerateSlabsFromWalls(bool bIsCeiling);
	bool CutStairwellHoleForSelected();
	bool ClearHolesOnSelectedFloor();
	bool GenerateRailingsForSelectedStairOrRamp();
	bool GenerateRailingsForSelectedFloor(bool bOnlyHoles);
	bool FitWallsToSelectedRoof();
	bool SaveSelectedAsPrefabJson();
	bool ImportPrefabFromJson();
	void RunLevelValidation();

	bool HasSelection() const { return SelectedActors.Num() > 0; }
	int32 GetSelectionCount() const { return SelectedActors.Num(); }
	bool HasSelectedWall() const { return Properties && Properties->bHasWallSelected; }
	bool HasSelectedRoof() const { return Properties && Properties->bHasRoofSelected; }
	bool IsDoorModeEnabled() const;
	bool HasSelectedOpening() const;
	bool HasSelectedFloorVertex() const;
	bool HasSelectedStairOrRamp() const;
	bool HasSelectedFloor() const;
	bool HasSelectedFloorWithHoles() const;
	AActor* GetSelectedBuildActor() const { return SelectedActor; }

protected:
	FInputRayHit FindWallHit(const FRay& WorldRay, AWorldCreationWallActor*& OutWall);
	FInputRayHit FindRayHit(const FRay& WorldRay, FVector& HitPos);

	void SelectSingleActor(AActor* Actor);
	void ToggleActorSelection(AActor* Actor);
	void DeselectAll();
	void UpdateSelectionState();
	void RefreshAnchors();
	void RebuildAnchorGrid();
	bool FindAnchorNear(const FVector& Pos, float Radius, FVector& OutAnchor) const;
	void DrawAnchorCross(FPrimitiveDrawInterface* PDI, const FVector& Pos, FColor Col) const;

	void SyncParamsFromSelectedActor();
	void UpdateTransformGizmo();
	void DestroyTransformGizmo();

	void OnBeginGizmoTransformEdit(UTransformProxy* Proxy);
	void OnGizmoTransformChanged(UTransformProxy* Proxy, FTransform Transform);
	void OnEndGizmoTransformEdit(UTransformProxy* Proxy);
	void OnPostUndoRedo();
	void EndActiveDragTransactions(bool bCancel = false);
	void HandleWheelAdjust(int32 Direction);
	void ApplyStepAdjust(int32 Direction, bool bWidth);

	/** 拖拽期间延后碰撞重建（记录受影响构件，释放时统一恢复碰撞） */
	void BeginCollisionDefer(AActor* Actor);
	void FlushDeferredCollision(bool bRebuildAffected);

	/** 检查是否点击到选中楼板的顶点或边中点（用于插入/拖拽楼板顶点） */
	bool TryBeginFloorVertexInteraction(const FVector& HitPos);

	/** 计算世界点沿墙体（直线或弧形）的距离 */
	float ComputePosAlongWall(const AWorldCreationWallActor* Wall, const FVector& WorldPos) const;

	/** 执行视口 2D 框选命中检测 */
	void CommitBoxSelection();

protected:
	UPROPERTY()
	TObjectPtr<UWorldCreationSelectToolProperties> Properties;

	UWorld* TargetWorld = nullptr;
	UWorldCreationEditorMode* ParentMode = nullptr;

	// 多选集合（Primary 为最后一个选中的构件）
	UPROPERTY()
	TArray<TObjectPtr<AActor>> SelectedActors;

	EBuildActorType SelectedType = EBuildActorType::None;

	UPROPERTY()
	TObjectPtr<AWorldCreationWallActor> SelectedWall = nullptr;

	UPROPERTY()
	TObjectPtr<AWorldCreationStairActor> SelectedStair = nullptr;

	UPROPERTY()
	TObjectPtr<AWorldCreationRampActor> SelectedRamp = nullptr;

	UPROPERTY()
	TObjectPtr<AWorldCreationFloorActor> SelectedFloor = nullptr;

	UPROPERTY()
	TObjectPtr<AWorldCreationBlockActor> SelectedBlock = nullptr;

	UPROPERTY()
	TObjectPtr<AWorldCreationRailingActor> SelectedRailing = nullptr;

	UPROPERTY()
	TObjectPtr<AWorldCreationRoofActor> SelectedRoof = nullptr;

	UPROPERTY()
	TObjectPtr<AActor> SelectedActor = nullptr;

	// 锚点
	TArray<FVector> PersistentAnchors;
	TMap<FIntPoint, TArray<int32>> AnchorGrid;
	bool bHasHighlightedAnchor = false;
	FVector HighlightedAnchor = FVector::ZeroVector;

	// 锚点拖拽
	bool bIsDraggingAnchor = false;
	FVector DraggedAnchorOriginalPos = FVector::ZeroVector;
	FVector DraggedAnchorCurrentPos = FVector::ZeroVector;

	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> DraggedAffectedActors;

	// 楼板独立顶点编辑状态
	int32 SelectedFloorVertexIndex = INDEX_NONE;
	bool bIsDraggingFloorVertex = false;
	FVector DraggedFloorVertexOrigPos = FVector::ZeroVector;
	int32 HoveredFloorVertexIndex = INDEX_NONE;
	int32 HoveredFloorEdgeIndex = INDEX_NONE;

	// 门洞预览
	bool bHasPreviewOpening = false;
	float PreviewOpeningPos = 0.0f;
	TWeakObjectPtr<AWorldCreationWallActor> PreviewOpeningWall;
	bool bIsDraggingOpening = false;

	// 视口 2D 框选状态
	bool bIsBoxSelecting = false;
	FVector2D BoxStartScreenPos = FVector2D::ZeroVector;
	FVector2D BoxCurrentScreenPos = FVector2D::ZeroVector;
	bool bBoxAddMode = false;
	bool bBoxSubtractMode = false;

	// Transform Gizmo
	UPROPERTY()
	TObjectPtr<UCombinedTransformGizmo> TransformGizmo = nullptr;

	UPROPERTY()
	TObjectPtr<UTransformProxy> TransformProxy = nullptr;

	// 原生事务追踪
	int32 ActiveAnchorTransactionIndex = INDEX_NONE;
	int32 ActiveFloorVertexTransactionIndex = INDEX_NONE;
	int32 ActiveOpeningTransactionIndex = INDEX_NONE;
	int32 ActiveGizmoTransactionIndex = INDEX_NONE;
	FDelegateHandle PostUndoRedoHandle;

	// 拖拽期间碰撞延后重建状态
	bool bCollisionDeferred = false;
	TArray<TWeakObjectPtr<AActor>> CollisionDeferredActors;
};
