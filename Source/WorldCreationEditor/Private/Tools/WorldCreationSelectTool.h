// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "InteractiveToolBuilder.h"
#include "BaseTools/ClickDragTool.h"
#include "BaseBehaviors/BehaviorTargetInterfaces.h"
#include "WorldCreationWallActor.h"
#include "WorldCreationStairActor.h"
#include "WorldCreationRampActor.h"
#include "WorldCreationFloorActor.h"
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
	Floor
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

	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "门洞宽度", EditCondition = "bDoorMode", EditConditionHides, UIMin = "10", UIMax = "400"))
	int32 OpeningWidth = 90;

	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "门洞高度", EditCondition = "bDoorMode", EditConditionHides, UIMin = "10", UIMax = "400"))
	int32 OpeningHeight = 210;

	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "门洞离地高度", EditCondition = "bDoorMode", EditConditionHides, UIMin = "0", UIMax = "300"))
	int32 OpeningZOffset = 0;

	// === 墙体参数（仅选中墙体时显示，多选时批量生效） ===
	UPROPERTY(EditAnywhere, Category = "选中墙体", meta = (DisplayName = "墙体高度", EditCondition = "bHasWallSelected", EditConditionHides, UIMin = "10", UIMax = "1000"))
	int32 WallHeight = 300;

	UPROPERTY(EditAnywhere, Category = "选中墙体", meta = (DisplayName = "墙体厚度", EditCondition = "bHasWallSelected", EditConditionHides, UIMin = "1", UIMax = "500"))
	int32 WallThickness = 20;

	UPROPERTY(EditAnywhere, Category = "选中墙体", meta = (DisplayName = "墙体材质", EditCondition = "bHasWallSelected", EditConditionHides))
	TObjectPtr<UMaterialInterface> WallMaterial = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "选中墙体", meta = (DisplayName = "墙体长度 (cm)", EditCondition = "bHasWallSelected", EditConditionHides))
	float WallLength = 0.0f;

	// === 选中楼梯参数 ===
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
class WORLDCREATIONEDITOR_API UWorldCreationSelectTool : public UInteractiveTool, public IClickDragBehaviorTarget
{
	GENERATED_BODY()

public:
	virtual void SetWorld(UWorld* World);
	void SetParentMode(UWorldCreationEditorMode* InMode);

	virtual void Setup() override;
	virtual void Shutdown(EToolShutdownType ShutdownType) override;
	virtual void Render(IToolsContextRenderAPI* RenderAPI) override;
	virtual void OnPropertyModified(UObject* PropertySet, FProperty* Property) override;

	virtual FInputRayHit CanBeginClickDragSequence(const FInputDeviceRay& PressPos) override;
	virtual void OnClickPress(const FInputDeviceRay& PressPos) override;
	virtual void OnClickDrag(const FInputDeviceRay& DragPos) override;
	virtual void OnClickRelease(const FInputDeviceRay& ReleasePos) override;
	virtual void OnTerminateDragSequence() override;

	// === 供 Slate 面板与快捷键调用的公共操作接口 ===
	bool DeleteSelected();
	void ClearSelection();
	void SelectAllOnActiveFloor();
	void HandleBackspaceAction();
	void ApplyOpeningPreset(int32 Width, int32 Height, int32 ZOffset);
	bool DeleteSelectedOpening();
	bool BakeSelectedToStaticMesh(bool bReplaceOriginal);
	bool BakeAllToStaticMesh(bool bReplaceOriginal);

	// === Phase 3 建筑联动操作 ===
	void GenerateSlabsFromWalls(bool bIsCeiling);
	bool CutStairwellHoleForSelected();
	bool ClearHolesOnSelectedFloor();

	bool HasSelection() const { return SelectedActors.Num() > 0; }
	int32 GetSelectionCount() const { return SelectedActors.Num(); }
	bool IsDoorModeEnabled() const;
	bool HasSelectedOpening() const;
	bool HasSelectedFloorVertex() const;
	bool HasSelectedStairOrRamp() const;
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
	void DrawAnchorCross(FPrimitiveDrawInterface* PDI, const FVector& Pos, FColor Col) const;

	void SyncParamsFromSelectedActor();
	void UpdateTransformGizmo();
	void DestroyTransformGizmo();

	void OnBeginGizmoTransformEdit(UTransformProxy* Proxy);
	void OnGizmoTransformChanged(UTransformProxy* Proxy, FTransform Transform);
	void OnEndGizmoTransformEdit(UTransformProxy* Proxy);
	void OnPostUndoRedo();
	void EndActiveDragTransactions(bool bCancel = false);

	/** 检查是否点击到选中楼板的顶点或边中点（用于插入/拖拽楼板顶点） */
	bool TryBeginFloorVertexInteraction(const FVector& HitPos);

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
	TObjectPtr<AActor> SelectedActor = nullptr;

	// 锚点
	TArray<FVector> PersistentAnchors;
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
};
