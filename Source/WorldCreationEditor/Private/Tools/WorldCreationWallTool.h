// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "InteractiveToolBuilder.h"
#include "BaseTools/ClickDragTool.h"
#include "BaseBehaviors/BehaviorTargetInterfaces.h"
#include "WorldCreationWallActor.h"
#include "WorldCreationWallTool.generated.h"

class UWorldCreationEditorMode;

/**
 * 墙体绘制模式枚举
 */
UENUM(BlueprintType)
enum class EWallDrawMode : uint8
{
	Polyline  UMETA(DisplayName = "连续折线"),
	Rectangle UMETA(DisplayName = "矩形房间"),
	Arc       UMETA(DisplayName = "三点弧形墙")
};

/**
 * 墙体绘制工具属性集
 */
UCLASS(Transient)
class WORLDCREATIONEDITOR_API UWorldCreationWallToolProperties : public UInteractiveToolPropertySet
{
	GENERATED_BODY()

public:
	UWorldCreationWallToolProperties();

	// === 绘制模式 ===
	UPROPERTY(EditAnywhere, Category = "绘制模式", meta = (DisplayName = "绘制模式"))
	EWallDrawMode DrawMode = EWallDrawMode::Polyline;

	UPROPERTY(EditAnywhere, Category = "绘制模式", meta = (DisplayName = "矩形自动生成地板", EditCondition = "DrawMode == EWallDrawMode::Rectangle", EditConditionHides))
	bool bRectAutoGenerateFloor = true;

	UPROPERTY(EditAnywhere, Category = "绘制模式", meta = (DisplayName = "弧形分段数", EditCondition = "DrawMode == EWallDrawMode::Arc", EditConditionHides, UIMin = "4", UIMax = "64"))
	int32 ArcSegments = 16;

	// === 墙体参数 ===
	UPROPERTY(EditAnywhere, Category = "墙体", meta = (DisplayName = "墙体高度", UIMin = "10", UIMax = "1000"))
	int32 WallHeight = 300;

	UPROPERTY(EditAnywhere, Category = "墙体", meta = (DisplayName = "墙体厚度", UIMin = "1", UIMax = "500"))
	int32 WallThickness = 20;

	UPROPERTY(EditAnywhere, Category = "墙体", meta = (DisplayName = "默认墙体材质"))
	TObjectPtr<UMaterialInterface> WallMaterial = nullptr;

	UPROPERTY(EditAnywhere, Category = "墙体", meta = (DisplayName = "外墙面材质 (+Y)"))
	TObjectPtr<UMaterialInterface> OuterMaterial = nullptr;

	UPROPERTY(EditAnywhere, Category = "墙体", meta = (DisplayName = "内墙面材质 (-Y)"))
	TObjectPtr<UMaterialInterface> InnerMaterial = nullptr;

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
class WORLDCREATIONEDITOR_API UWorldCreationWallTool : public UInteractiveTool, public IClickDragBehaviorTarget, public IMouseWheelBehaviorTarget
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

	// IMouseWheelBehaviorTarget
	virtual FInputRayHit ShouldRespondToMouseWheel(const FInputDeviceRay& CurrentPos) override;
	virtual void OnMouseWheelScrollUp(const FInputDeviceRay& CurrentPos) override;
	virtual void OnMouseWheelScrollDown(const FInputDeviceRay& CurrentPos) override;

	/** 供快捷键与 Slate 面板调用的操作接口 */
	void FinishCurrentChain();
	void CancelDrawing();
	void UndoLastWallSegment();
	void GenerateSlabsFromClosedWalls(bool bIsCeiling);
	void SetDrawMode(EWallDrawMode NewMode);
	/** 按固定步长调整墙体厚度 / 高度（Direction: +1 增大, -1 减小） */
	void AdjustWidth(int32 Direction);
	void AdjustHeight(int32 Direction);
	EWallDrawMode GetDrawMode() const { return Properties ? Properties->DrawMode : EWallDrawMode::Polyline; }
	bool IsCurrentlyDrawing() const { return bIsDrawing; }

protected:
	FInputRayHit FindRayHit(const FRay& WorldRay, FVector& HitPos);
	void UpdatePreview();
	void SpawnWallActor();
	void SpawnRectangleRoom();
	void SpawnCurvedWallActor();
	float ComputeArcOffsetFromPoint(const FVector& Pt) const;
	void StopDrawing();
	bool IsNearStartPoint(const FVector& TestPoint) const;
	FVector SnapEndPoint(const FVector& RawEnd) const;
	FVector SnapEndPointWithLength(const FVector& RawEnd) const;
	FVector SnapToAnchor(const FVector& RawPos, bool& bOutSnapped) const;
	void DrawAnchorCross(FPrimitiveDrawInterface* PDI, const FVector& Pos, FColor Col) const;
	void RefreshAnchorsFromWorld();
	void HandleWheelAdjust(int32 Direction);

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

	// 弧形墙三点绘制状态（0=未开始, 1=拉弦终点, 2=拖弧高偏移）
	int32 ArcStage = 0;
	float CurrentArcOffset = 0.0f;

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
