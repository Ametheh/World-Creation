// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "InteractiveToolBuilder.h"
#include "BaseTools/ClickDragTool.h"
#include "WorldCreationRampActor.h"
#include "WorldCreationCommandHistory.h"
#include "WorldCreationRampTool.generated.h"

class UWorldCreationEditorMode;

UCLASS(Transient)
class WORLDCREATION_API UWorldCreationRampToolProperties : public UInteractiveToolPropertySet
{
	GENERATED_BODY()

public:
	UWorldCreationRampToolProperties();

	UPROPERTY(EditAnywhere, Category = "坡道", meta = (DisplayName = "坡道宽度", UIMin = "10", UIMax = "1000"))
	int32 RampWidth = 100;

	UPROPERTY(EditAnywhere, Category = "坡道", meta = (DisplayName = "起始高度", UIMin = "-500", UIMax = "500"))
	int32 StartHeight = 0;

	UPROPERTY(EditAnywhere, Category = "坡道", meta = (DisplayName = "终止高度", UIMin = "-500", UIMax = "500"))
	int32 EndHeight = 100;

	UPROPERTY(EditAnywhere, Category = "坡道", meta = (DisplayName = "坡道材质"))
	UMaterialInterface* RampMaterial = nullptr;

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

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "坡道数量"))
	int32 RampCount = 0;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "状态提示"))
	FString StatusText = TEXT("点击设置起点");
};

UCLASS()
class WORLDCREATION_API UWorldCreationRampToolBuilder : public UInteractiveToolBuilder
{
	GENERATED_BODY()

public:
	void SetParentMode(UWorldCreationEditorMode* InMode) { ParentMode = InMode; }
	virtual bool CanBuildTool(const FToolBuilderState& SceneState) const override { return true; }
	virtual UInteractiveTool* BuildTool(const FToolBuilderState& SceneState) const override;

	UWorldCreationEditorMode* ParentMode = nullptr;
};

UCLASS()
class WORLDCREATION_API UWorldCreationRampTool : public UInteractiveTool, public IClickDragBehaviorTarget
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
	void SpawnRampActor();
	void StopDrawing();
	FVector SnapEndPoint(const FVector& RawEnd) const;
	FVector SnapToAnchor(const FVector& RawPos, bool& bOutSnapped) const;
	void DrawAnchorCross(FPrimitiveDrawInterface* PDI, const FVector& Pos, FColor Col) const;
	void RefreshAnchorsFromWorld();

protected:
	UPROPERTY()
	TObjectPtr<UWorldCreationRampToolProperties> Properties;

	UWorld* TargetWorld = nullptr;
	UWorldCreationEditorMode* ParentMode = nullptr;

	FVector StartPoint = FVector::ZeroVector;
	FVector EndPoint = FVector::ZeroVector;
	bool bIsDrawing = false;
	bool bDragActive = false;

	UPROPERTY()
	TArray<AWorldCreationRampActor*> SpawnedRamps;

	TArray<FVector> PersistentAnchors;

	// 锚点高亮
	bool bHasHighlightedAnchor = false;
	FVector HighlightedAnchor = FVector::ZeroVector;
};
