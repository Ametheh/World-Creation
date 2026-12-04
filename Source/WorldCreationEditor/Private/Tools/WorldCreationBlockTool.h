// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "InteractiveToolBuilder.h"
#include "BaseTools/ClickDragTool.h"
#include "WorldCreationBlockActor.h"
#include "WorldCreationBlockTool.generated.h"

class UWorldCreationEditorMode;

/**
 * 柱 / 过梁 / 掩体工具属性集
 */
UCLASS(Transient)
class WORLDCREATIONEDITOR_API UWorldCreationBlockToolProperties : public UInteractiveToolPropertySet
{
	GENERATED_BODY()

public:
	UWorldCreationBlockToolProperties();

	UPROPERTY()
	bool bIsCylinder = false;

	UPROPERTY(EditAnywhere, Category = "构件", meta = (DisplayName = "构件类型"))
	EWorldCreationBlockShape Shape = EWorldCreationBlockShape::SquareColumn;

	UPROPERTY(EditAnywhere, Category = "构件", meta = (DisplayName = "自动贴合当前层高"))
	bool bAutoFitStoryHeight = true;

	UPROPERTY(EditAnywhere, Category = "构件", meta = (DisplayName = "长度/宽度 X (cm)", UIMin = "10", UIMax = "1000"))
	int32 Width = 40;

	UPROPERTY(EditAnywhere, Category = "构件", meta = (DisplayName = "深度/厚度 Y (cm)", UIMin = "10", UIMax = "1000"))
	int32 Depth = 40;

	UPROPERTY(EditAnywhere, Category = "构件", meta = (DisplayName = "高度 Z (cm)", UIMin = "10", UIMax = "1000"))
	int32 Height = 300;

	UPROPERTY(EditAnywhere, Category = "构件", meta = (DisplayName = "离地偏移 (cm)", UIMin = "-500", UIMax = "1000"))
	int32 ZOffset = 0;

	UPROPERTY(EditAnywhere, Category = "构件", meta = (DisplayName = "朝向角 (Yaw)", UIMin = "-180", UIMax = "180"))
	int32 Yaw = 0;

	UPROPERTY(EditAnywhere, Category = "构件", meta = (DisplayName = "圆柱分段数", EditCondition = "bIsCylinder", EditConditionHides, UIMin = "6", UIMax = "48"))
	int32 CylinderSides = 16;

	UPROPERTY(EditAnywhere, Category = "构件", meta = (DisplayName = "材质"))
	TObjectPtr<UMaterialInterface> BlockMaterial = nullptr;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "启用网格吸附"))
	bool bEnableGridSnap = true;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "网格大小 (cm)", EditCondition = "bEnableGridSnap", UIMin = "5", UIMax = "200"))
	int32 GridSize = 20;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "显示并吸附锚点"))
	bool bShowAnchors = true;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "已放置数量"))
	int32 PlacedCount = 0;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "状态提示"))
	FString StatusText = TEXT("点击放置柱/掩体，或拖动两点直接拉伸过梁与掩体");
};

UCLASS()
class WORLDCREATIONEDITOR_API UWorldCreationBlockToolBuilder : public UInteractiveToolBuilder
{
	GENERATED_BODY()

public:
	void SetParentMode(UWorldCreationEditorMode* InMode) { ParentMode = InMode; }
	virtual bool CanBuildTool(const FToolBuilderState& SceneState) const override { return true; }
	virtual UInteractiveTool* BuildTool(const FToolBuilderState& SceneState) const override;

	UWorldCreationEditorMode* ParentMode = nullptr;
};

/**
 * 柱 / 过梁 / 掩体块交互放置工具
 * - 方柱/圆柱：点击放置（自动吸附锚点/网格，可选自动匹配当前层高）
 * - 过梁/掩体：支持单击固定尺寸放置，或左键拖拉两点动态定义跨度与朝向
 */
UCLASS()
class WORLDCREATIONEDITOR_API UWorldCreationBlockTool : public UInteractiveTool, public IClickDragBehaviorTarget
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

	/** Slate 面板快捷预设 */
	void ApplyPreset(EWorldCreationBlockShape Shape, int32 InWidth, int32 InDepth, int32 InHeight, int32 InZOffset, bool bFitStoryHeight, const FString& PresetLabel);
	void RotateYaw(int32 DeltaDegrees);
	void CancelDragging();

protected:
	FInputRayHit FindRayHit(const FRay& WorldRay, FVector& HitPos) const;
	FVector SnapPosition(const FVector& RawPos, bool& bOutSnappedAnchor) const;
	void RefreshAnchorsFromWorld();
	FBlockParameters BuildCurrentPreviewParams() const;
	void SpawnBlock(const FBlockParameters& Params);
	void DrawBlockWireframe(FPrimitiveDrawInterface* PDI, const FBlockParameters& Params, const FColor& Color, float Thickness) const;
	void SyncPropertiesToMode();

protected:
	UPROPERTY()
	TObjectPtr<UWorldCreationBlockToolProperties> Properties;

	UWorld* TargetWorld = nullptr;
	UWorldCreationEditorMode* ParentMode = nullptr;

	bool bHasHoverPos = false;
	FVector HoverPos = FVector::ZeroVector;
	bool bHasHighlightedAnchor = false;
	FVector HighlightedAnchor = FVector::ZeroVector;

	bool bIsDragging = false;
	FVector DragStartPos = FVector::ZeroVector;
	FVector DragEndPos = FVector::ZeroVector;

	TArray<FVector> PersistentAnchors;
};
