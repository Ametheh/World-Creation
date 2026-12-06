// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "WorldCreationWallActor.h"
#include "WorldCreationBlockActor.h"
#include "WorldCreationEditorSettings.generated.h"

/**
 * 按楼层绑定的参考平面图配置
 */
USTRUCT(BlueprintType)
struct WORLDCREATIONEDITOR_API FWorldCreationFloorPlanBinding
{
	GENERATED_BODY()

	UPROPERTY(Config, EditAnywhere, Category = "参考图")
	FString ImagePath;

	UPROPERTY(Config, EditAnywhere, Category = "参考图")
	bool bShowImage = true;

	UPROPERTY(Config, EditAnywhere, Category = "参考图")
	int32 ScaleCm = 500;

	UPROPERTY(Config, EditAnywhere, Category = "参考图")
	int32 Opacity = 80;

	UPROPERTY(Config, EditAnywhere, Category = "参考图")
	int32 OffsetX = 0;

	UPROPERTY(Config, EditAnywhere, Category = "参考图")
	int32 OffsetY = 0;

	UPROPERTY(Config, EditAnywhere, Category = "参考图")
	float Yaw = 0.0f;

	UPROPERTY(Config, EditAnywhere, Category = "参考图")
	int32 ZOffset = 1;
};

/**
 * WorldCreation 编辑器持久化设置（自动保存至 EditorPerProjectUserSettings）
 */
UCLASS(Config = EditorPerProjectUserSettings, DefaultConfig, meta = (DisplayName = "World Creation"))
class WORLDCREATIONEDITOR_API UWorldCreationEditorSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UWorldCreationEditorSettings();

	virtual FName GetContainerName() const override { return TEXT("Editor"); }
	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }
	virtual FName GetSectionName() const override { return TEXT("WorldCreation"); }

	// === 全局工作平面与工程化偏好 ===
	UPROPERTY(Config, EditAnywhere, Category = "工作流", meta = (DisplayName = "默认标准层高 (cm)", ClampMin = "50.0", ClampMax = "2000.0"))
	float StoryHeight = 300.0f;

	UPROPERTY(Config, EditAnywhere, Category = "工作流", meta = (DisplayName = "锁定绘制点到楼层工作平面"))
	bool bLockToWorkPlane = true;

	UPROPERTY(Config, EditAnywhere, Category = "工作流", meta = (DisplayName = "显示多层参考网格"))
	bool bShowWorkPlaneGrid = true;

	UPROPERTY(Config, EditAnywhere, Category = "工作流", meta = (DisplayName = "Outliner 自动按楼层与类型归档"))
	bool bAutoOrganizeOutliner = true;

	UPROPERTY(Config, EditAnywhere, Category = "工作流", meta = (DisplayName = "新建构件自动套用白盒刻度材质方案"))
	bool bAutoApplyWhiteboxPalette = false;

	// === 墙体工具记忆 ===
	UPROPERTY(Config)
	int32 WallDrawMode = 0;

	UPROPERTY(Config)
	bool bWallRectAutoFloor = true;

	UPROPERTY(Config)
	int32 WallArcSegments = 16;

	UPROPERTY(Config)
	int32 WallHeight = 300;

	UPROPERTY(Config)
	int32 WallThickness = 20;

	UPROPERTY(Config)
	int32 WallCloseThreshold = 50;

	UPROPERTY(Config)
	bool bWallAngleSnap = false;

	UPROPERTY(Config)
	int32 WallSnapAngle = 15;

	UPROPERTY(Config)
	bool bWallLengthSnap = false;

	UPROPERTY(Config)
	int32 WallSnapLength = 100;

	UPROPERTY(Config)
	bool bWallShowAnchors = false;

	// === 选择与门洞工具记忆 ===
	UPROPERTY(Config)
	bool bSelectShowAnchors = true;

	UPROPERTY(Config)
	bool bSelectLengthSnap = false;

	UPROPERTY(Config)
	int32 SelectSnapLength = 100;

	UPROPERTY(Config)
	int32 OpeningWidth = 90;

	UPROPERTY(Config)
	int32 OpeningHeight = 210;

	UPROPERTY(Config)
	int32 OpeningZOffset = 0;

	UPROPERTY(Config)
	EWallOpeningShape OpeningShape = EWallOpeningShape::Rectangle;

	UPROPERTY(Config)
	int32 OpeningArchSegments = 12;

	UPROPERTY(Config)
	bool bOpeningGenerateFrame = false;

	UPROPERTY(Config)
	int32 OpeningFrameThickness = 6;

	UPROPERTY(Config)
	int32 OpeningFrameDepthOffset = 3;

	UPROPERTY(Config)
	EWallOpeningFillType OpeningFillType = EWallOpeningFillType::None;

	UPROPERTY(Config)
	int32 OpeningDoorOpenAngle = 45;

	UPROPERTY(Config)
	bool bOpeningFlipDoorSwing = false;

	UPROPERTY(Config)
	bool bOpeningFillHasCollision = false;

	// === 楼板 / 楼梯 / 坡道 / 柱掩体 / 护栏记忆 ===
	UPROPERTY(Config)
	int32 FloorThickness = 20;

	UPROPERTY(Config)
	bool bFloorGridSnap = true;

	UPROPERTY(Config)
	int32 FloorGridSize = 10;

	UPROPERTY(Config)
	bool bFloorSnapToWallTops = true;

	UPROPERTY(Config)
	int32 FloorSnapThreshold = 30;

	UPROPERTY(Config)
	int32 StairWidth = 120;

	UPROPERTY(Config)
	int32 StairHeight = 150;

	UPROPERTY(Config)
	int32 StairStepCount = 10;

	UPROPERTY(Config)
	int32 RampWidth = 100;

	UPROPERTY(Config)
	int32 RampStartHeight = 0;

	UPROPERTY(Config)
	int32 RampEndHeight = 100;

	UPROPERTY(Config)
	EWorldCreationBlockShape BlockShape = EWorldCreationBlockShape::SquareColumn;

	UPROPERTY(Config)
	bool bBlockAutoFitStoryHeight = true;

	UPROPERTY(Config)
	int32 BlockWidth = 40;

	UPROPERTY(Config)
	int32 BlockDepth = 40;

	UPROPERTY(Config)
	int32 BlockHeight = 300;

	UPROPERTY(Config)
	int32 BlockZOffset = 0;

	UPROPERTY(Config)
	int32 BlockCylinderSides = 16;

	UPROPERTY(Config)
	int32 RailingHeight = 105;

	UPROPERTY(Config)
	int32 RailingPostSpacing = 120;

	UPROPERTY(Config)
	int32 RailingHandrailWidth = 8;

	UPROPERTY(Config)
	int32 RailingPostSize = 6;

	UPROPERTY(Config)
	bool bRailingMiddleRail = true;

	UPROPERTY(Config)
	bool bRailingBottomRail = false;

	// === 材质软路径持久化 ===
	UPROPERTY(Config)
	FSoftObjectPath WallMaterialPath;

	UPROPERTY(Config)
	FSoftObjectPath WallOuterMaterialPath;

	UPROPERTY(Config)
	FSoftObjectPath WallInnerMaterialPath;

	UPROPERTY(Config)
	FSoftObjectPath FloorMaterialPath;

	UPROPERTY(Config)
	FSoftObjectPath StairMaterialPath;

	UPROPERTY(Config)
	FSoftObjectPath RampMaterialPath;

	UPROPERTY(Config)
	FSoftObjectPath BlockMaterialPath;

	UPROPERTY(Config)
	FSoftObjectPath RailingMaterialPath;

	// === 分楼层参考平面图绑定 ===
	UPROPERTY(Config)
	TMap<int32, FWorldCreationFloorPlanBinding> ReferenceFloorBindings;
};
