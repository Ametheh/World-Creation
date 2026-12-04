// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "InteractiveToolBuilder.h"
#include "BaseTools/ClickDragTool.h"
#include "WorldCreationWallActor.h"
#include "WorldCreationWallTool.generated.h"

class UWorldCreationEditorMode;

/**
 * 墙体绘制工具属性集
 */
UCLASS(Transient)
class WORLDCREATIONEDITOR_API UWorldCreationWallToolProperties : public UInteractiveToolPropertySet
{
	GENERATED_BODY()

public:
	UWorldCreationWallToolProperties();

	// === 墙体参数 ===
	UPROPERTY(EditAnywhere, Category = "墙体", meta = (DisplayName = "墙体高度", UIMin = "10", UIMax = "1000"))
	int32 WallHeight = 300;

	UPROPERTY(EditAnywhere, Category = "墙体", meta = (DisplayName = "墙体厚度", UIMin = "1", UIMax = "500"))
	int32 WallThickness = 20;

	UPROPERTY(EditAnywhere, Category = "墙体", meta = (DisplayName = "墙体材质"))
	UMaterialInterface* WallMaterial = nullptr;

	UPROPERTY(EditAnywhere, Category = "墙体", meta = (DisplayName = "闭合阈值", UIMin = "10", UIMax = "200"))
	int32 CloseThreshold = 50;

	// === 角度吸附 ===
	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "启用角度吸附"))
	bool bEnableAngleSnap = false;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "吸附角度", UIMin = "5", UIMax = "90"))
	int32 SnapAngle = 15;

	// === 长度吸附 ===
	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "启用长度吸附"))
	bool bEnableLengthSnap = false;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "吸附长度", UIMin = "10", UIMax = "1000"))
	int32 SnapLength = 100;

	// === 操作 ===
	UPROPERTY(EditAnywhere, Category = "操作", meta = (DisplayName = "显示锚点"))
	bool bShowAnchors = false;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "T字/十字自动打断墙体"))
	bool bAutoSplitIntersectingWalls = true;

	// === 信息 ===
	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "当前长度"))
	float CurrentLength = 0.0f;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "墙体数量"))
	int32 WallCount = 0;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "状态提示"))
	FString StatusText = TEXT("点击设置起点");
};

/**
 * 墙体绘制工具构建器
 */
UCLASS()
class WORLDCREATIONEDITOR_API UWorldCreationWallToolBuilder : public UInteractiveToolBuilder
{
	GENERATED_BODY()

public:
	void SetParentMode(UWorldCreationEditorMode* InMode) { ParentMode = InMode; }
	virtual bool CanBuildTool(const FToolBuilderState& SceneState) const override { return true; }
	virtual UInteractiveTool* BuildTool(const FToolBuilderState& SceneState) const override;

	UWorldCreationEditorMode* ParentMode = nullptr;
};

/**
 * 墙体绘制工具
 */
UCLASS()
class WORLDCREATIONEDITOR_API UWorldCreationWallTool : public UInteractiveTool, public IClickDragBehaviorTarget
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
	virtual void OnTerminateDragSequence() override {}

	/** 供快捷键与 Slate 面板调用的操作接口 */
	void FinishCurrentChain();
	void CancelDrawing();
	void UndoLastWallSegment();
	void GenerateSlabsFromClosedWalls(bool bIsCeiling);
	bool IsCurrentlyDrawing() const { return bIsDrawing; }

protected:
	FInputRayHit FindRayHit(const FRay& WorldRay, FVector& HitPos);
	void UpdatePreview();
	void SpawnWallActor();
	void StopDrawing();
	bool IsNearStartPoint(const FVector& TestPoint) const;
	FVector SnapEndPoint(const FVector& RawEnd) const;
	FVector SnapEndPointWithLength(const FVector& RawEnd) const;
	FVector SnapToAnchor(const FVector& RawPos, bool& bOutSnapped) const;
	void DrawAnchorCross(FPrimitiveDrawInterface* PDI, const FVector& Pos, FColor Col) const;
	void RefreshAnchorsFromWorld();

protected:
	UPROPERTY()
	TObjectPtr<UWorldCreationWallToolProperties> Properties;

	UWorld* TargetWorld = nullptr;
	UWorldCreationEditorMode* ParentMode = nullptr;

	FVector StartPoint = FVector::ZeroVector;
	FVector EndPoint = FVector::ZeroVector;
	FVector FirstStartPoint = FVector::ZeroVector;

	bool bIsDrawing = false;
	bool bHasValidStart = false;
	bool bHasFirstWall = false;

	// Hover 高亮锚点
	bool bHasHighlightedAnchor = false;
	FVector HighlightedAnchor = FVector::ZeroVector;

	// T 字路口墙中段吸附高亮
	bool bHasTJunctionSnap = false;
	FVector TJunctionSnapPos = FVector::ZeroVector;

	UPROPERTY()
	AWorldCreationWallActor* PreviewWallActor = nullptr;

	UPROPERTY()
	TArray<AWorldCreationWallActor*> SpawnedWalls;

	// 锚点（直接存储，不依赖读回）
	TArray<FVector> PersistentAnchors;
};
