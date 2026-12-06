// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "InteractiveToolBuilder.h"
#include "BaseTools/ClickDragTool.h"
#include "WorldCreationRoofActor.h"
#include "WorldCreationRoofTool.generated.h"

class UWorldCreationEditorMode;

/**
 * 屋顶绘制模式
 */
UENUM(BlueprintType)
enum class EWorldCreationRoofDrawMode : uint8
{
	Rectangle UMETA(DisplayName = "矩形拉框"),
	Polygon   UMETA(DisplayName = "多边形点选")
};

/**
 * 屋顶绘制工具属性集
 */
UCLASS(Transient)
class WORLDCREATIONEDITOR_API UWorldCreationRoofToolProperties : public UInteractiveToolPropertySet
{
	GENERATED_BODY()

public:
	UWorldCreationRoofToolProperties();

	UPROPERTY(EditAnywhere, Category = "绘制模式", meta = (DisplayName = "绘制模式"))
	EWorldCreationRoofDrawMode DrawMode = EWorldCreationRoofDrawMode::Rectangle;

	UPROPERTY(EditAnywhere, Category = "屋顶参数", meta = (DisplayName = "屋顶类型"))
	EWorldCreationRoofType RoofType = EWorldCreationRoofType::Gable;

	UPROPERTY(EditAnywhere, Category = "屋顶参数", meta = (DisplayName = "基准高度 Z (cm)"))
	int32 BaseZ = 300;

	UPROPERTY(EditAnywhere, Category = "屋顶参数", meta = (DisplayName = "坡度角 (°)", UIMin = "5", UIMax = "65", ClampMin = "5", ClampMax = "65"))
	int32 PitchAngle = 30;

	UPROPERTY(EditAnywhere, Category = "屋顶参数", meta = (DisplayName = "朝向角 Yaw (°)", UIMin = "-180", UIMax = "180"))
	int32 OrientationYaw = 0;

	UPROPERTY(EditAnywhere, Category = "屋顶参数", meta = (DisplayName = "挑檐宽度 (cm)", UIMin = "0", UIMax = "200", ClampMin = "0", ClampMax = "200"))
	int32 Overhang = 40;

	UPROPERTY(EditAnywhere, Category = "屋顶参数", meta = (DisplayName = "屋面厚度 (cm)", UIMin = "5", UIMax = "100", ClampMin = "5", ClampMax = "100"))
	int32 RoofThickness = 20;

	UPROPERTY(EditAnywhere, Category = "女儿墙", meta = (DisplayName = "女儿墙高度 (cm)", UIMin = "10", UIMax = "300", ClampMin = "10", ClampMax = "300"))
	int32 ParapetHeight = 100;

	UPROPERTY(EditAnywhere, Category = "女儿墙", meta = (DisplayName = "女儿墙厚度 (cm)", UIMin = "5", UIMax = "100", ClampMin = "5", ClampMax = "100"))
	int32 ParapetThickness = 20;

	UPROPERTY(EditAnywhere, Category = "材质", meta = (DisplayName = "屋面材质"))
	UMaterialInterface* RoofMaterial = nullptr;

	UPROPERTY(EditAnywhere, Category = "材质", meta = (DisplayName = "檐口/底板材质"))
	UMaterialInterface* FasciaMaterial = nullptr;

	UPROPERTY(EditAnywhere, Category = "联动", meta = (DisplayName = "生成后自动贴合下方山墙"))
	bool bAutoFitWalls = true;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "启用网格吸附"))
	bool bEnableGridSnap = true;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "网格尺寸 (cm)", UIMin = "1", UIMax = "100"))
	int32 GridSize = 10;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "吸附到墙顶端点"))
	bool bSnapToWallTops = true;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "锚点吸附阈值 (cm)", UIMin = "5", UIMax = "100"))
	int32 SnapAnchorThreshold = 30;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "状态提示"))
	FString StatusText = TEXT("点击放置屋顶第一角点");
};

/**
 * 屋顶工具构建器
 */
UCLASS()
class WORLDCREATIONEDITOR_API UWorldCreationRoofToolBuilder : public UInteractiveToolBuilder
{
	GENERATED_BODY()

public:
	void SetParentMode(UWorldCreationEditorMode* InMode) { ParentMode = InMode; }
	virtual bool CanBuildTool(const FToolBuilderState& SceneState) const override { return true; }
	virtual UInteractiveTool* BuildTool(const FToolBuilderState& SceneState) const override;

	UWorldCreationEditorMode* ParentMode = nullptr;
};

/**
 * 屋顶绘制工具 - 支持矩形拉框/多边形绘制、实时屋顶预览、闭合墙体一键生屋顶与墙体山墙自动贴合
 */
UCLASS()
class WORLDCREATIONEDITOR_API UWorldCreationRoofTool : public UInteractiveTool, public IClickDragBehaviorTarget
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

	// IClickDragBehaviorTarget
	virtual FInputRayHit CanBeginClickDragSequence(const FInputDeviceRay& PressPos) override;
	virtual void OnClickPress(const FInputDeviceRay& PressPos) override;
	virtual void OnClickDrag(const FInputDeviceRay& DragPos) override;
	virtual void OnClickRelease(const FInputDeviceRay& ReleasePos) override;
	virtual void OnTerminateDragSequence() override {}

	/** 快捷键 / Toolkit 操作接口 */
	void SyncHeightFromWorkPlane();
	void SetDrawMode(EWorldCreationRoofDrawMode NewMode);
	EWorldCreationRoofDrawMode GetDrawMode() const;
	void SetRoofType(EWorldCreationRoofType NewType);
	EWorldCreationRoofType GetRoofType() const;
	void RotateOrientationBy(float DeltaYaw);
	void TriggerClosePolygon();
	void RemoveLastVertex();
	void CancelDrawing();
	void GenerateRoofsFromClosedWalls();
	void FitWallsToActiveFloorRoofs();

protected:
	FInputRayHit FindRayHit(const FRay& WorldRay, FVector& HitPos);
	FVector SnapPoint(const FVector& RawPos, bool& bOutSnappedAnchor) const;
	void RefreshWallTopAnchors();
	FRoofParameters BuildRoofParamsFromProperties(float OverrideYaw = TNumericLimits<float>::Lowest()) const;
	TArray<FVector> BuildCurrentPreviewVertices() const;
	void UpdatePreview();
	void SpawnRoofFromVertices(const TArray<FVector>& Verts, float AutoYaw);
	void UpdateStatusText();

	UPROPERTY()
	TObjectPtr<UWorldCreationRoofToolProperties> Properties;

	UWorld* TargetWorld = nullptr;
	UWorldCreationEditorMode* ParentMode = nullptr;

	// 矩形模式两点 / 多边形模式顶点序列
	bool bHasRectStart = false;
	FVector RectStartPoint = FVector::ZeroVector;
	TArray<FVector> PolygonVertices;

	FVector HoverPoint = FVector::ZeroVector;
	bool bHasHoverPoint = false;
	bool bHasHighlightedAnchor = false;
	FVector HighlightedAnchor = FVector::ZeroVector;

	TArray<FVector> WallTopAnchors;

	UPROPERTY()
	AWorldCreationRoofActor* PreviewRoofActor = nullptr;
};
