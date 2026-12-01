// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "InteractiveToolBuilder.h"
#include "BaseTools/ClickDragTool.h"
#include "BaseBehaviors/BehaviorTargetInterfaces.h"
#include "WorldCreationWallActor.h"
#include "WorldCreationStairActor.h"
#include "WorldCreationRampActor.h"
#include "WorldCreationFloorActor.h"
#include "WorldCreationCommandHistory.h"
#include "WorldCreationSelectTool.generated.h"

class UWorldCreationEditorMode;
class UCombinedTransformGizmo;
class UTransformProxy;

/**
 * 选择工具属性集
 */
UCLASS(Transient)
class WORLDCREATION_API UWorldCreationSelectToolProperties : public UInteractiveToolPropertySet
{
	GENERATED_BODY()

public:
	UWorldCreationSelectToolProperties();

	// === 显示锚点 ===
	UPROPERTY(EditAnywhere, Category = "操作", meta = (DisplayName = "显示锚点"))
	bool bShowAnchors = true;

	// === 墙体参数 ===
	UPROPERTY(EditAnywhere, Category = "墙体", meta = (DisplayName = "墙体高度", UIMin = "10", UIMax = "1000"))
	int32 WallHeight = 300;

	UPROPERTY(EditAnywhere, Category = "墙体", meta = (DisplayName = "墙体厚度", UIMin = "1", UIMax = "500"))
	int32 WallThickness = 20;

	UPROPERTY(EditAnywhere, Category = "墙体", meta = (DisplayName = "墙体材质"))
	UMaterialInterface* WallMaterial = nullptr;

	UPROPERTY(EditAnywhere, Category = "墙体", meta = (DisplayName = "闭合阈值", UIMin = "10", UIMax = "200"))
	int32 CloseThreshold = 50;

	// === 吸附 ===
	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "启用长度吸附"))
	bool bEnableLengthSnap = false;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "吸附长度", UIMin = "10", UIMax = "1000"))
	int32 SnapLength = 100;

	// === 选中楼梯参数 ===
	UPROPERTY(EditAnywhere, Category = "选中楼梯", meta = (DisplayName = "楼梯宽度", UIMin = "10", UIMax = "1000"))
	int32 StairWidth = 120;

	UPROPERTY(EditAnywhere, Category = "选中楼梯", meta = (DisplayName = "楼梯高度", UIMin = "10", UIMax = "500"))
	int32 StairHeight = 150;

	UPROPERTY(EditAnywhere, Category = "选中楼梯", meta = (DisplayName = "台阶数", UIMin = "1", UIMax = "50"))
	int32 StepCount = 10;

	UPROPERTY(EditAnywhere, Category = "选中楼梯", meta = (DisplayName = "楼梯材质"))
	UMaterialInterface* StairMaterial = nullptr;

	// === 选中斜坡参数 ===
	UPROPERTY(EditAnywhere, Category = "选中坡道", meta = (DisplayName = "坡道宽度", UIMin = "10", UIMax = "1000"))
	int32 RampWidth = 100;

	UPROPERTY(EditAnywhere, Category = "选中坡道", meta = (DisplayName = "起始高度", UIMin = "-500", UIMax = "500"))
	int32 RampStartHeight = 0;

	UPROPERTY(EditAnywhere, Category = "选中坡道", meta = (DisplayName = "终止高度", UIMin = "-500", UIMax = "500"))
	int32 RampEndHeight = 100;

	UPROPERTY(EditAnywhere, Category = "选中坡道", meta = (DisplayName = "坡道材质"))
	UMaterialInterface* RampMaterial = nullptr;

	// === 操作 ===
	UPROPERTY(EditAnywhere, Category = "操作", meta = (DisplayName = "删除选中项"))
	bool bDeleteWall = false;

	// === 门洞模式 ===
	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "启用门洞模式"))
	bool bDoorMode = false;

	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "选中门洞索引"))
	int32 SelectedOpeningIndex = -1;

	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "门洞宽度", UIMin = "10", UIMax = "300"))
	int32 OpeningWidth = 90;

	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "门洞高度", UIMin = "10", UIMax = "300"))
	int32 OpeningHeight = 210;

	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "门洞离地高度", UIMin = "0", UIMax = "200"))
	int32 OpeningZOffset = 0;

	// === 删除门洞 ===
	UPROPERTY(EditAnywhere, Category = "门洞模式", meta = (DisplayName = "删除选中门洞"))
	bool bDeleteSelectedOpening = false;

	// === 撤回重做 ===
	UPROPERTY(EditAnywhere, Category = "操作", meta = (DisplayName = "撤回"))
	bool bUndo = false;

	UPROPERTY(EditAnywhere, Category = "操作", meta = (DisplayName = "重做"))
	bool bRedo = false;

	// === 信息 ===
	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "墙体长度"))
	float WallLength = 0.0f;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "选中构件"))
	FString SelectedBuildName = TEXT("无");

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "状态提示"))
	FString StatusText = TEXT("点击建筑构件以选中");
};

/**
 * 选择工具构建器
 */
UCLASS()
class WORLDCREATION_API UWorldCreationSelectToolBuilder : public UInteractiveToolBuilder
{
	GENERATED_BODY()

public:
	void SetParentMode(UWorldCreationEditorMode* InMode) { ParentMode = InMode; }
	virtual bool CanBuildTool(const FToolBuilderState& SceneState) const override { return true; }
	virtual UInteractiveTool* BuildTool(const FToolBuilderState& SceneState) const override;

	UWorldCreationEditorMode* ParentMode = nullptr;
};

/**
 * 墙体/楼梯/斜坡选择工具 — 支持选中/拖拽锚点/操作轴移动
 */
UCLASS()
class WORLDCREATION_API UWorldCreationSelectTool : public UInteractiveTool, public IClickDragBehaviorTarget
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
	virtual void OnTerminateDragSequence() override {}

protected:
	FInputRayHit FindWallHit(const FRay& WorldRay, AWorldCreationWallActor*& OutWall);
	FInputRayHit FindRayHit(const FRay& WorldRay, FVector& HitPos);
	bool SelectWall(AWorldCreationWallActor* Wall);
	void SelectStair(AWorldCreationStairActor* Stair);
	void SelectRamp(AWorldCreationRampActor* Ramp);
	void DeselectAll();
	void RefreshAnchors();
	void DrawAnchorCross(FPrimitiveDrawInterface* PDI, const FVector& Pos, FColor Col) const;

	/** 同步选中Actor的参数回Properties */
	void SyncParamsFromSelectedActor();

	/** 创建/更新 Transform Gizmo */
	void UpdateTransformGizmo();
	void DestroyTransformGizmo();
	
	/** Gizmo 变换回调 */
	UFUNCTION()
	void OnGizmoTransformChanged(UTransformProxy* Proxy, FTransform Transform);

protected:
	UPROPERTY()
	TObjectPtr<UWorldCreationSelectToolProperties> Properties;

	UWorld* TargetWorld = nullptr;
	UWorldCreationEditorMode* ParentMode = nullptr;

	// 选中的构建元素
	EBuildActorType SelectedType = EBuildActorType::None;

	UPROPERTY()
	AWorldCreationWallActor* SelectedWall = nullptr;

	UPROPERTY()
	AWorldCreationStairActor* SelectedStair = nullptr;

	UPROPERTY()
	AWorldCreationRampActor* SelectedRamp = nullptr;

	// 锚点
	TArray<FVector> PersistentAnchors;

	// 锚点高亮
	bool bHasHighlightedAnchor = false;
	FVector HighlightedAnchor = FVector::ZeroVector;

	// 锚点拖拽
	bool bIsDraggingAnchor = false;
	FVector DraggedAnchorOriginalPos = FVector::ZeroVector;
	FVector DraggedAnchorCurrentPos = FVector::ZeroVector;

	// 拖拽开始时保存的原始参数（用于撤回）
	UPROPERTY()
	TArray<FWallParameters> SavedWallParams;

	UPROPERTY()
	TArray<FStairParameters> SavedStairParams;

	UPROPERTY()
	TArray<FRampParameters> SavedRampParams;

	TArray<FFloorParameters> SavedFloorParams;

	TArray<TArray<FVector>> SavedFloorVertices;

	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> SavedAffectedActors;

	// 门洞预览
	bool bHasPreviewOpening = false;
	float PreviewOpeningPos = 0.0f;
	AWorldCreationWallActor* PreviewOpeningWall = nullptr;

	// Transform Gizmo
	UPROPERTY()
	UCombinedTransformGizmo* TransformGizmo = nullptr;

	UPROPERTY()
	UTransformProxy* TransformProxy = nullptr;

	// 当前选中的 Actor（用于 Gizmo）
	AActor* SelectedActor = nullptr;
};
