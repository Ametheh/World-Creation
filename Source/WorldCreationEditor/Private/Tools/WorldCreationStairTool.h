// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "InteractiveToolBuilder.h"
#include "BaseTools/ClickDragTool.h"
#include "BaseBehaviors/BehaviorTargetInterfaces.h"
#include "WorldCreationStairActor.h"
#include "WorldCreationStairTool.generated.h"

class UWorldCreationEditorMode;

UCLASS(Transient)
class WORLDCREATIONEDITOR_API UWorldCreationStairToolProperties : public UInteractiveToolPropertySet
{
	GENERATED_BODY()

public:
	UWorldCreationStairToolProperties();

	UPROPERTY(EditAnywhere, Category = "形态与样式", meta = (DisplayName = "楼梯形态"))
	EWorldCreationStairShape StairShape = EWorldCreationStairShape::Straight;

	UPROPERTY(EditAnywhere, Category = "形态与样式", meta = (DisplayName = "底板样式"))
	EWorldCreationStairStyle StairStyle = EWorldCreationStairStyle::Solid;

	UPROPERTY(EditAnywhere, Category = "形态与样式", meta = (DisplayName = "悬挑板厚 (cm)", UIMin = "6", UIMax = "60", EditCondition = "StairStyle == EWorldCreationStairStyle::OpenSlab"))
	int32 SlabThickness = 18;

	UPROPERTY(EditAnywhere, Category = "转角/旋转参数", meta = (DisplayName = "向右转折 (+Y)", EditCondition = "StairShape == EWorldCreationStairShape::LShape || StairShape == EWorldCreationStairShape::UShape"))
	bool bTurnRight = true;

	UPROPERTY(EditAnywhere, Category = "转角/旋转参数", meta = (DisplayName = "休息平台进深 (cm)", UIMin = "60", UIMax = "300", EditCondition = "StairShape == EWorldCreationStairShape::LShape || StairShape == EWorldCreationStairShape::UShape"))
	int32 LandingDepth = 120;

	UPROPERTY(EditAnywhere, Category = "转角/旋转参数", meta = (DisplayName = "U型梯井间距 (cm)", UIMin = "0", UIMax = "200", EditCondition = "StairShape == EWorldCreationStairShape::UShape"))
	int32 WellGap = 30;

	UPROPERTY(EditAnywhere, Category = "转角/旋转参数", meta = (DisplayName = "旋转中柱半径 (cm)", UIMin = "8", UIMax = "120", EditCondition = "StairShape == EWorldCreationStairShape::Spiral"))
	int32 InnerRadius = 25;

	UPROPERTY(EditAnywhere, Category = "转角/旋转参数", meta = (DisplayName = "旋转总角度 (°)", UIMin = "90", UIMax = "720", EditCondition = "StairShape == EWorldCreationStairShape::Spiral"))
	int32 TotalSweepAngle = 270;

	UPROPERTY(EditAnywhere, Category = "转角/旋转参数", meta = (DisplayName = "顺时针盘旋", EditCondition = "StairShape == EWorldCreationStairShape::Spiral"))
	bool bClockwise = true;

	UPROPERTY(EditAnywhere, Category = "楼梯", meta = (DisplayName = "楼梯宽度", UIMin = "10", UIMax = "1000"))
	int32 StairWidth = 120;

	UPROPERTY(EditAnywhere, Category = "楼梯", meta = (DisplayName = "楼梯高度", UIMin = "10", UIMax = "500"))
	int32 StairHeight = 150;

	UPROPERTY(EditAnywhere, Category = "楼梯", meta = (DisplayName = "台阶数", UIMin = "1", UIMax = "50"))
	int32 StepCount = 10;

	UPROPERTY(EditAnywhere, Category = "楼梯", meta = (DisplayName = "楼梯材质"))
	UMaterialInterface* StairMaterial = nullptr;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "启用角度吸附"))
	bool bEnableAngleSnap = false;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "吸附角度", UIMin = "5", UIMax = "90"))
	int32 SnapAngle = 15;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "启用长度吸附"))
	bool bEnableLengthSnap = false;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "吸附长度", UIMin = "10", UIMax = "1000"))
	int32 SnapLength = 100;

	UPROPERTY(EditAnywhere, Category = "操作", meta = (DisplayName = "显示锚点"))
	bool bShowAnchors = false;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "当前长度"))
	float CurrentLength = 0.0f;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "楼梯数量"))
	int32 StairCount = 0;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "状态提示"))
	FString StatusText = TEXT("点击设置起点");
};

UCLASS()
class WORLDCREATIONEDITOR_API UWorldCreationStairToolBuilder : public UInteractiveToolBuilder
{
	GENERATED_BODY()

public:
	void SetParentMode(UWorldCreationEditorMode* InMode) { ParentMode = InMode; }
	virtual bool CanBuildTool(const FToolBuilderState& SceneState) const override { return true; }
	virtual UInteractiveTool* BuildTool(const FToolBuilderState& SceneState) const override;

	UWorldCreationEditorMode* ParentMode = nullptr;
};

UCLASS()
class WORLDCREATIONEDITOR_API UWorldCreationStairTool : public UInteractiveTool, public IClickDragBehaviorTarget, public IMouseWheelBehaviorTarget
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

	void CancelDrawing();
	/** 按固定步长调整楼梯宽度 / 高度（Direction: +1 增大, -1 减小） */
	void AdjustWidth(int32 Direction);
	void AdjustHeight(int32 Direction);
	void FitToActiveStoryHeight();
	void SetStairShape(EWorldCreationStairShape NewShape);
	EWorldCreationStairShape GetStairShape() const;
	void ToggleOpenSlabStyle();
	bool IsOpenSlabStyle() const;

protected:
	FInputRayHit FindRayHit(const FRay& WorldRay, FVector& HitPos);
	void SpawnStairActor();
	void StopDrawing();
	FVector SnapEndPoint(const FVector& RawEnd) const;
	FVector SnapToAnchor(const FVector& RawPos, bool& bOutSnapped) const;
	void DrawAnchorCross(FPrimitiveDrawInterface* PDI, const FVector& Pos, FColor Col) const;
	void RefreshAnchorsFromWorld();
	void HandleWheelAdjust(int32 Direction);

protected:
	UPROPERTY()
	TObjectPtr<UWorldCreationStairToolProperties> Properties;

	UWorld* TargetWorld = nullptr;
	UWorldCreationEditorMode* ParentMode = nullptr;

	FVector StartPoint = FVector::ZeroVector;
	FVector EndPoint = FVector::ZeroVector;
	bool bIsDrawing = false;
	bool bDragActive = false;

	UPROPERTY()
	TArray<AWorldCreationStairActor*> SpawnedStairs;

	TArray<FVector> PersistentAnchors;

	// 锚点高亮
	bool bHasHighlightedAnchor = false;
	FVector HighlightedAnchor = FVector::ZeroVector;
};
