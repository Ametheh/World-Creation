// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "InteractiveToolBuilder.h"
#include "BaseTools/ClickDragTool.h"
#include "WorldCreationRailingActor.h"
#include "WorldCreationRailingTool.generated.h"

class UWorldCreationEditorMode;

/**
 * 护栏绘制工具属性集
 */
UCLASS(Transient)
class WORLDCREATIONEDITOR_API UWorldCreationRailingToolProperties : public UInteractiveToolPropertySet
{
	GENERATED_BODY()

public:
	UWorldCreationRailingToolProperties();

	UPROPERTY(EditAnywhere, Category = "护栏", meta = (DisplayName = "护栏高度 (cm)", UIMin = "30", UIMax = "250"))
	int32 RailingHeight = 105;

	UPROPERTY(EditAnywhere, Category = "护栏", meta = (DisplayName = "立柱间距 (cm)", UIMin = "30", UIMax = "400"))
	int32 PostSpacing = 120;

	UPROPERTY(EditAnywhere, Category = "护栏", meta = (DisplayName = "扶手宽度 (cm)", UIMin = "2", UIMax = "30"))
	int32 HandrailWidth = 8;

	UPROPERTY(EditAnywhere, Category = "护栏", meta = (DisplayName = "立柱尺寸 (cm)", UIMin = "2", UIMax = "30"))
	int32 PostSize = 6;

	UPROPERTY(EditAnywhere, Category = "护栏", meta = (DisplayName = "包含中横杆"))
	bool bIncludeMiddleRail = true;

	UPROPERTY(EditAnywhere, Category = "护栏", meta = (DisplayName = "包含下横杆"))
	bool bIncludeBottomRail = false;

	UPROPERTY(EditAnywhere, Category = "护栏", meta = (DisplayName = "护栏材质"))
	TObjectPtr<UMaterialInterface> RailingMaterial = nullptr;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "连续绘制模式"))
	bool bContinuousChain = true;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "启用角度吸附"))
	bool bEnableAngleSnap = false;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "吸附角度", EditCondition = "bEnableAngleSnap", UIMin = "5", UIMax = "90"))
	int32 SnapAngle = 15;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "启用长度吸附"))
	bool bEnableLengthSnap = false;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "吸附长度 (cm)", EditCondition = "bEnableLengthSnap", UIMin = "10", UIMax = "500"))
	int32 SnapLength = 50;

	UPROPERTY(EditAnywhere, Category = "吸附", meta = (DisplayName = "显示并吸附锚点"))
	bool bShowAnchors = true;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "当前段长度 (cm)"))
	float CurrentLength = 0.0f;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "已生成护栏段"))
	int32 RailingCount = 0;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "状态提示"))
	FString StatusText = TEXT("点击放置护栏起点（支持连续绘制，Enter 结束段 / Esc 取消）");
};

UCLASS()
class WORLDCREATIONEDITOR_API UWorldCreationRailingToolBuilder : public UInteractiveToolBuilder
{
	GENERATED_BODY()

public:
	void SetParentMode(UWorldCreationEditorMode* InMode) { ParentMode = InMode; }
	virtual bool CanBuildTool(const FToolBuilderState& SceneState) const override { return true; }
	virtual UInteractiveTool* BuildTool(const FToolBuilderState& SceneState) const override;

	UWorldCreationEditorMode* ParentMode = nullptr;
};

/**
 * 护栏连续绘制工具（支持水平护栏与跨高度斜向护栏）
 */
UCLASS()
class WORLDCREATIONEDITOR_API UWorldCreationRailingTool : public UInteractiveTool, public IClickDragBehaviorTarget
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

	bool IsCurrentlyDrawing() const { return bIsDrawing; }
	void FinishCurrentChain();
	void CancelDrawing();
	void UndoLastSegment();

protected:
	FInputRayHit FindRayHit(const FRay& WorldRay, FVector& HitPos) const;
	FVector SnapPoint(const FVector& RawPos, bool bApplyRelativeSnaps, bool& bOutSnappedAnchor) const;
	void RefreshAnchorsFromWorld();
	void SpawnRailingSegment(const FVector& P0, const FVector& P1);
	void SyncPropertiesToMode();

protected:
	UPROPERTY()
	TObjectPtr<UWorldCreationRailingToolProperties> Properties;

	UWorld* TargetWorld = nullptr;
	UWorldCreationEditorMode* ParentMode = nullptr;

	bool bIsDrawing = false;
	FVector StartPoint = FVector::ZeroVector;
	FVector CurrentEndPoint = FVector::ZeroVector;

	bool bHasHighlightedAnchor = false;
	FVector HighlightedAnchor = FVector::ZeroVector;
	TArray<FVector> PersistentAnchors;

	UPROPERTY()
	TArray<TWeakObjectPtr<AWorldCreationRailingActor>> SpawnedRailings;
};
