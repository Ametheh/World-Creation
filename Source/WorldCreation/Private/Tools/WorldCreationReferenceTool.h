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
class WORLDCREATION_API UWorldCreationReferenceToolProperties : public UInteractiveToolPropertySet
{
	GENERATED_BODY()

public:
	UWorldCreationReferenceToolProperties();

	UPROPERTY(EditAnywhere, Category = "参考图", meta = (DisplayName = "显示参考图"))
	bool bShowReferenceImage = false;

	UPROPERTY(EditAnywhere, Category = "参考图", meta = (DisplayName = "加载参考图", EditCondition = "bShowReferenceImage"))
	bool bLoadReferenceImage = false;

	UPROPERTY(EditAnywhere, Category = "参考图", meta = (DisplayName = "清除参考图", EditCondition = "bShowReferenceImage"))
	bool bClearReferenceImage = false;

	UPROPERTY(EditAnywhere, Category = "参考图", meta = (DisplayName = "参考图尺寸", EditCondition = "bShowReferenceImage", UIMin = "10", UIMax = "10000"))
	int32 ReferenceImageScale = 500;

	UPROPERTY(EditAnywhere, Category = "参考图", meta = (DisplayName = "不透明度", EditCondition = "bShowReferenceImage", UIMin = "0", UIMax = "100"))
	int32 ReferenceImageOpacity = 100;

	UPROPERTY(EditAnywhere, Category = "参考图", meta = (DisplayName = "X 轴偏移", EditCondition = "bShowReferenceImage"))
	int32 ReferenceImageOffsetX = 0;

	UPROPERTY(EditAnywhere, Category = "参考图", meta = (DisplayName = "Y 轴偏移", EditCondition = "bShowReferenceImage"))
	int32 ReferenceImageOffsetY = 0;

	UPROPERTY(EditAnywhere, Category = "参考图", meta = (DisplayName = "高度 (Z)", EditCondition = "bShowReferenceImage"))
	int32 ReferenceImageHeight = 0;
};

/**
 * 参考图工具构建器
 */
UCLASS()
class WORLDCREATION_API UWorldCreationReferenceToolBuilder : public UInteractiveToolBuilder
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
class WORLDCREATION_API UWorldCreationReferenceTool : public USingleClickTool
{
	GENERATED_BODY()

public:
	virtual void SetWorld(UWorld* World);
	void SetParentMode(UWorldCreationEditorMode* InMode);

	virtual void Setup() override;
	virtual void Shutdown(EToolShutdownType ShutdownType) override;
	virtual void OnPropertyModified(UObject* PropertySet, FProperty* Property) override;

	void LoadReferenceImage();
	void LoadReferenceImageFromPath(const FString& FilePath);
	void ClearReferenceImage();
	void UpdateReferenceImage();
	void DestroyReferenceImage();
	void ApplyPersistentSettings();
	AWorldCreationFloorPlanActor* FindExistingActor() const;

protected:
	UPROPERTY()
	TObjectPtr<UWorldCreationReferenceToolProperties> Properties;

	UWorld* TargetWorld = nullptr;
	UWorldCreationEditorMode* ParentMode = nullptr;

	UPROPERTY()
	AWorldCreationFloorPlanActor* ReferenceImageActor = nullptr;
};
