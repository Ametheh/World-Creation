// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "InteractiveToolBuilder.h"
#include "BaseTools/ClickDragTool.h"
#include "WorldCreationFloorActor.h"
#include "WorldCreationFloorTool.generated.h"

class UWorldCreationEditorMode;

/**
 * 楼板绘制工具属性集
 */
UCLASS(Transient)
class WORLDCREATIONEDITOR_API UWorldCreationFloorToolProperties : public UInteractiveToolPropertySet
{
	GENERATED_BODY()

public:
	UWorldCreationFloorToolProperties();

	UPROPERTY(EditAnywhere, Category = "楼板", meta = (DisplayName = "楼板厚度", UIMin = "1", UIMax = "100"))
	int32 FloorThickness = 20;

	UPROPERTY(EditAnywhere, Category = "楼板", meta = (DisplayName = "楼板高度", UIMin = "0", UIMax = "1000"))
	int32 FloorHeight = 0;

	UPROPERTY(EditAnywhere, Category = "楼板", meta = (DisplayName = "楼板材质"))
	UMaterialInterface* FloorMaterial = nullptr;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "启用网格吸附"))
	bool bEnableGridSnap = true;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "网格尺寸", UIMin = "1", UIMax = "50"))
	int32 GridSize = 10;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "吸附到墙顶"))
	bool bSnapToWallTops = true;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "锚点吸附阈值", UIMin = "5", UIMax = "100"))
	int32 SnapAnchorThreshold = 30;

	UPROPERTY(EditAnywhere, Category = "开洞", meta = (DisplayName = "楼板开洞模式（绘制洞口/楼梯井）"))
	bool bCutHoleMode = false;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "顶点数"))
	int32 VertexCount = 0;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "状态提示"))
	FString StatusText = TEXT("点击放置第一个顶点");
};

/**
 * 楼板绘制工具构建器
 */
UCLASS()
class WORLDCREATIONEDITOR_API UWorldCreationFloorToolBuilder : public UInteractiveToolBuilder
{
	GENERATED_BODY()

public:
	void SetParentMode(UWorldCreationEditorMode* InMode) { ParentMode = InMode; }
	virtual bool CanBuildTool(const FToolBuilderState& SceneState) const override { return true; }
	virtual UInteractiveTool* BuildTool(const FToolBuilderState& SceneState) const override;

	UWorldCreationEditorMode* ParentMode = nullptr;
};

/**
 * 楼板绘制工具
 */
UCLASS()
class WORLDCREATIONEDITOR_API UWorldCreationFloorTool : public UInteractiveTool, public IClickDragBehaviorTarget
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

	/** 供快捷键、楼层切换与 Slate 面板调用的操作接口 */
	void SyncHeightFromWorkPlane();
	void TriggerClosePolygon();
	void RemoveLastVertex();
	void CancelDrawing();
	void ToggleCutHoleMode();
	void GenerateSlabsFromClosedWalls(bool bIsCeiling);
	bool IsCutHoleMode() const;
	int32 GetCurrentVertexCount() const { return CurrentVertices.Num(); }

protected:
	FInputRayHit FindRayHit(const FRay& WorldRay, FVector& HitPos);
	FVector SnapToGrid(const FVector& Pos) const;
	FVector SnapToAnchor(const FVector& RawPos, bool& bOutSnapped) const;
	void RefreshAnchorsFromWorld();
	void UpdatePreview();
	void SpawnFloorActor();
	void FinishDrawing();
	void ClosePolygon();
	bool IsNearFirstVertex(const FVector& TestPoint) const;
	void UpdateStatusText();
	void DrawLine(FPrimitiveDrawInterface* PDI, const FVector& Start, const FVector& End, FColor Color) const;

protected:
	UPROPERTY()
	TObjectPtr<UWorldCreationFloorToolProperties> Properties;

	UWorld* TargetWorld = nullptr;
	UWorldCreationEditorMode* ParentMode = nullptr;

	TArray<FVector> CurrentVertices;
	FVector HoverPoint = FVector::ZeroVector;
	bool bHasHoverPoint = false;
	bool bIsDrawing = false;

	UPROPERTY()
	AWorldCreationFloorActor* PreviewFloorActor = nullptr;

	UPROPERTY()
	TArray<AWorldCreationFloorActor*> SpawnedFloors;

	// 墙顶锚点
	TArray<FVector> WallTopAnchors;
	bool bHasHighlightedAnchor = false;
	FVector HighlightedAnchor = FVector::ZeroVector;
};
