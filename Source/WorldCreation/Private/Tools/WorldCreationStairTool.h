// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "InteractiveToolBuilder.h"
#include "BaseTools/ClickDragTool.h"
#include "WorldCreationStairActor.h"
#include "WorldCreationCommandHistory.h"
#include "WorldCreationStairTool.generated.h"

class UWorldCreationEditorMode;

UCLASS(Transient)
class WORLDCREATION_API UWorldCreationStairToolProperties : public UInteractiveToolPropertySet
{
	GENERATED_BODY()

public:
	UWorldCreationStairToolProperties();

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

	// === 撤回重做 ===
	UPROPERTY(EditAnywhere, Category = "操作", meta = (DisplayName = "撤回"))
	bool bUndo = false;

	UPROPERTY(EditAnywhere, Category = "操作", meta = (DisplayName = "重做"))
	bool bRedo = false;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "当前长度"))
	float CurrentLength = 0.0f;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "楼梯数量"))
	int32 StairCount = 0;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "状态提示"))
	FString StatusText = TEXT("点击设置起点");
};

UCLASS()
class WORLDCREATION_API UWorldCreationStairToolBuilder : public UInteractiveToolBuilder
{
	GENERATED_BODY()

public:
	void SetParentMode(UWorldCreationEditorMode* InMode) { ParentMode = InMode; }
	virtual bool CanBuildTool(const FToolBuilderState& SceneState) const override { return true; }
	virtual UInteractiveTool* BuildTool(const FToolBuilderState& SceneState) const override;

	UWorldCreationEditorMode* ParentMode = nullptr;
};

UCLASS()
class WORLDCREATION_API UWorldCreationStairTool : public UInteractiveTool, public IClickDragBehaviorTarget
{
	GENERATED_BODY()

public:
	virtual void SetWorld(UWorld* World);
	void SetParentMode(UWorldCreationEditorMode* InMode);

	virtual void Setup() override;
	virtual void Render(IToolsContextRenderAPI* RenderAPI) override;
	virtual void DrawHUD(FCanvas* Canvas, IToolsContextRenderAPI* RenderAPI) override;
	virtual void OnPropertyModified(UObject* PropertySet, FProperty* Property) override;

	virtual FInputRayHit CanBeginClickDragSequence(const FInputDeviceRay& PressPos) override;
	virtual void OnClickPress(const FInputDeviceRay& PressPos) override;
	virtual void OnClickDrag(const FInputDeviceRay& DragPos) override;
	virtual void OnClickRelease(const FInputDeviceRay& ReleasePos) override;
	virtual void OnTerminateDragSequence() override;

protected:
	FInputRayHit FindRayHit(const FRay& WorldRay, FVector& HitPos);
	void SpawnStairActor();
	void StopDrawing();
	FVector SnapEndPoint(const FVector& RawEnd) const;
	FVector SnapToAnchor(const FVector& RawPos, bool& bOutSnapped) const;
	void DrawAnchorCross(FPrimitiveDrawInterface* PDI, const FVector& Pos, FColor Col) const;
	void RefreshAnchorsFromWorld();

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
