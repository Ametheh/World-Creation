// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "WorldCreationWallActor.h"
#include "WorldCreationStairActor.h"
#include "WorldCreationBlockActor.h"
#include "WorldCreationRoofActor.h"
#include "WorldCreationBlueprintSchema.generated.h"

/**
 * 墙体开洞 JSON 描述
 */
USTRUCT(BlueprintType)
struct WORLDCREATIONEDITOR_API FWCWallOpeningBlueprint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float Position = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float Width = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float Height = 210.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float ZOffset = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	EWallOpeningShape Shape = EWallOpeningShape::Rectangle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	int32 ArchSegments = 12;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	bool bGenerateFrame = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float FrameThickness = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float FrameDepthOffset = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	EWallOpeningFillType FillType = EWallOpeningFillType::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float DoorOpenAngle = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	bool bFlipDoorSwing = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	bool bFillHasCollision = false;
};

/**
 * 墙体 JSON 描述
 */
USTRUCT(BlueprintType)
struct WORLDCREATIONEDITOR_API FWCWallBlueprint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FVector StartPoint = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FVector EndPoint = FVector(300.0f, 0.0f, 0.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float Height = 300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float Thickness = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	EWallTopProfile TopProfile = EWallTopProfile::Flat;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float EndHeight = 300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float PeakOffsetRatio = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float PeakHeight = 450.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	bool bIsCurved = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float CurveArcOffset = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	int32 ArcSegments = 16;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	bool bAutoMiter = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	int32 FloorLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString WallMaterialPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString OuterMaterialPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString InnerMaterialPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString FrameMaterialPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString LeafMaterialPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	TArray<FWCWallOpeningBlueprint> Openings;
};

/**
 * 楼板洞口 JSON 描述
 */
USTRUCT(BlueprintType)
struct WORLDCREATIONEDITOR_API FWCFloorHoleBlueprint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	TArray<FVector> Vertices;
};

/**
 * 楼板 JSON 描述
 */
USTRUCT(BlueprintType)
struct WORLDCREATIONEDITOR_API FWCFloorBlueprint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	TArray<FVector> Vertices;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	TArray<FWCFloorHoleBlueprint> Holes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float Thickness = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float Height = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	int32 FloorLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString FloorMaterialPath;
};

/**
 * 楼梯 JSON 描述
 */
USTRUCT(BlueprintType)
struct WORLDCREATIONEDITOR_API FWCStairBlueprint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	EWorldCreationStairShape Shape = EWorldCreationStairShape::Straight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	EWorldCreationStairStyle Style = EWorldCreationStairStyle::Solid;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float SlabThickness = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FVector StartPoint = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FVector EndPoint = FVector(300.0f, 0.0f, 0.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float Width = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float TotalHeight = 300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	int32 StepCount = 16;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	bool bTurnRight = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float FirstFlightStepRatio = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float LandingDepth = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float WellGap = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float InnerRadius = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float OuterRadius = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float TotalSweepAngle = 270.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	bool bClockwise = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	bool bUseRampSimpleCollision = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	int32 FloorLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString StairMaterialPath;
};

/**
 * 坡道 JSON 描述
 */
USTRUCT(BlueprintType)
struct WORLDCREATIONEDITOR_API FWCRampBlueprint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FVector StartPoint = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FVector EndPoint = FVector(300.0f, 0.0f, 0.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float Width = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float StartHeight = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float EndHeight = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	int32 FloorLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString RampMaterialPath;
};

/**
 * 柱/过梁/掩体块 JSON 描述
 */
USTRUCT(BlueprintType)
struct WORLDCREATIONEDITOR_API FWCBlockBlueprint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	EWorldCreationBlockShape Shape = EWorldCreationBlockShape::SquareColumn;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float Yaw = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float Width = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float Depth = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float Height = 300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float ZOffset = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	int32 CylinderSides = 16;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	int32 FloorLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString BlockMaterialPath;
};

/**
 * 护栏 JSON 描述
 */
USTRUCT(BlueprintType)
struct WORLDCREATIONEDITOR_API FWCRailingBlueprint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FVector StartPoint = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FVector EndPoint = FVector(200.0f, 0.0f, 0.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float StartZOffset = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float EndZOffset = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float RailingHeight = 105.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float HandrailWidth = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float HandrailThickness = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float PostSpacing = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float PostSize = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	bool bIncludeMiddleRail = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	bool bIncludeBottomRail = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	int32 FloorLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString RailingMaterialPath;
};

/**
 * 屋顶 JSON 描述
 */
USTRUCT(BlueprintType)
struct WORLDCREATIONEDITOR_API FWCRoofBlueprint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	EWorldCreationRoofType RoofType = EWorldCreationRoofType::Gable;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	TArray<FVector> BaseVertices;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float BaseZ = 300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float PitchAngle = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	bool bUseExplicitRidgeHeight = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float RidgeHeight = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float OrientationYaw = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float RidgeOffset = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float Overhang = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float RoofThickness = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float ParapetHeight = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float ParapetThickness = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	int32 FloorLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString RoofMaterialPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString FasciaMaterialPath;
};

/**
 * 统一关卡 / Prefab 白盒蓝图根协议（schemaVersion: "1.3"）
 * 同时服务于 Prefab 模板复用与 AI/Python 程序化白盒关卡生成
 */
USTRUCT(BlueprintType)
struct WORLDCREATIONEDITOR_API FWorldCreationLevelBlueprint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString SchemaVersion = TEXT("1.3");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	FString Name = TEXT("WhiteboxBlueprint");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	float StoryHeight = 300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	TArray<FWCWallBlueprint> Walls;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	TArray<FWCFloorBlueprint> Floors;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	TArray<FWCStairBlueprint> Stairs;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	TArray<FWCRampBlueprint> Ramps;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	TArray<FWCBlockBlueprint> Blocks;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	TArray<FWCRailingBlueprint> Railings;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blueprint")
	TArray<FWCRoofBlueprint> Roofs;
};

/**
 * 白盒关卡体检单条诊断问题（供人工检查或 AI 闭环自修正）
 */
USTRUCT(BlueprintType)
struct WORLDCREATIONEDITOR_API FWCValidationIssue
{
	GENERATED_BODY()

	/** "Error" / "Warning" / "Info" */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Validation")
	FString Severity = TEXT("Warning");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Validation")
	FString Category;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Validation")
	FString ActorLabel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Validation")
	FString Message;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Validation")
	FVector Location = FVector::ZeroVector;
};

/**
 * 白盒关卡体检报告（支持直接序列化为 JSON）
 */
USTRUCT(BlueprintType)
struct WORLDCREATIONEDITOR_API FWorldCreationValidationReport
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Validation")
	int32 TotalActorsChecked = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Validation")
	int32 ErrorCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Validation")
	int32 WarningCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Validation")
	TArray<FWCValidationIssue> Issues;
};
