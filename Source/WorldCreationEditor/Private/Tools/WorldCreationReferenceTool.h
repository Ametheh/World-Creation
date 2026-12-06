// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "InteractiveToolBuilder.h"
#include "BaseTools/SingleClickTool.h"
#include "WorldCreationFloorPlanActor.h"
#include "WorldCreationReferenceTool.generated.h"

class UWorldCreationEditorMode;

/**
 * 参考图工具属性集
 */
UCLASS(Transient)
class WORLDCREATIONEDITOR_API UWorldCreationReferenceToolProperties : public UInteractiveToolPropertySet
{
	GENERATED_BODY()

public:
	UWorldCreationReferenceToolProperties();

	UPROPERTY(EditAnywhere, Category = "参考图", meta = (DisplayName = "显示参考图"))
	bool bShowReferenceImage = false;

	UPROPERTY(EditAnywhere, Category = "参考图", meta = (DisplayName = "参考图尺寸", EditCondition = "bShowReferenceImage", UIMin = "10", UIMax = "10000"))
	int32 ReferenceImageScale = 500;

	UPROPERTY(EditAnywhere, Category = "参考图", meta = (DisplayName = "不透明度", EditCondition = "bShowReferenceImage", UIMin = "0", UIMax = "100"))
	int32 ReferenceImageOpacity = 100;

	UPROPERTY(EditAnywhere, Category = "参考图", meta = (DisplayName = "X 轴偏移", EditCondition = "bShowReferenceImage"))
	int32 ReferenceImageOffsetX = 0;

	UPROPERTY(EditAnywhere, Category = "参考图", meta = (DisplayName = "Y 轴偏移", EditCondition = "bShowReferenceImage"))
	int32 ReferenceImageOffsetY = 0;

	UPROPERTY(EditAnywhere, Category = "参考图", meta = (DisplayName = "旋转角度 (Yaw)", EditCondition = "bShowReferenceImage", UIMin = "-180", UIMax = "180"))
	float ReferenceImageYaw = 0.0f;

	UPROPERTY(EditAnywhere, Category = "参考图", meta = (DisplayName = "高度 (Z)", EditCondition = "bShowReferenceImage"))
	int32 ReferenceImageHeight = 0;

	UPROPERTY(EditAnywhere, Category = "比例尺校准", meta = (DisplayName = "两点目标实际长度 (cm)", UIMin = "10", UIMax = "20000"))
	int32 CalibrationTargetCm = 300;

	UPROPERTY(VisibleAnywhere, Category = "信息", meta = (DisplayName = "状态提示"))
	FString StatusText = TEXT("可导入平面图、按楼层自动切换，或点击「两点校准比例尺」精准定标");
};

/**
 * 参考图工具构建器
 */
UCLASS()
class WORLDCREATIONEDITOR_API UWorldCreationReferenceToolBuilder : public UInteractiveToolBuilder
{
	GENERATED_BODY()

public:
	void SetParentMode(UWorldCreationEditorMode* InMode) { ParentMode = InMode; }
	virtual bool CanBuildTool(const FToolBuilderState& SceneState) const override { return true; }
	virtual UInteractiveTool* BuildTool(const FToolBuilderState& SceneState) const override;

	UWorldCreationEditorMode* ParentMode = nullptr;
};

/**
 * 参考图管理工具 - 提供导入平面图作为参照的UI控制
 */
UCLASS()
class WORLDCREATIONEDITOR_API UWorldCreationReferenceTool : public USingleClickTool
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
	virtual FInputRayHit IsHitByClick(const FInputDeviceRay& ClickPos) override;
	virtual void OnClicked(const FInputDeviceRay& ClickPos) override;

	void LoadReferenceImage();
	void LoadReferenceImageFromPath(const FString& FilePath);
	void ClearReferenceImage();
	void UpdateReferenceImage();
	void DestroyReferenceImage();
	void ApplyPersistentSettings();
	void SyncActiveFloorBinding();
	void RotateBy(float DeltaDegrees);
	void BeginTwoPointCalibration();
	void CancelCalibration();
	bool IsCalibrating() const { return CalibrationStep > 0; }
	AWorldCreationFloorPlanActor* FindExistingActor() const;

protected:
	bool RaycastReferencePlane(const FRay& WorldRay, FVector& OutHitPos) const;

	UPROPERTY()
	TObjectPtr<UWorldCreationReferenceToolProperties> Properties;

	UWorld* TargetWorld = nullptr;
	UWorldCreationEditorMode* ParentMode = nullptr;

	UPROPERTY()
	AWorldCreationFloorPlanActor* ReferenceImageActor = nullptr;

	// 两点比例尺校准状态（0=关闭, 1=选点A, 2=选点B）
	int32 CalibrationStep = 0;
	FVector CalibrationPointA = FVector::ZeroVector;
	FVector CalibrationHoverPos = FVector::ZeroVector;
	bool bHasCalibrationHover = false;
};
