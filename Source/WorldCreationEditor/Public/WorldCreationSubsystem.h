// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "EditorSubsystem.h"
#include "WorldCreationBlueprintSchema.h"
#include "WorldCreationMeshBaker.h"
#include "WorldCreationWallActor.h"
#include "WorldCreationFloorActor.h"
#include "WorldCreationStairActor.h"
#include "WorldCreationRampActor.h"
#include "WorldCreationBlockActor.h"
#include "WorldCreationRailingActor.h"
#include "WorldCreationRoofActor.h"
#include "WorldCreationSubsystem.generated.h"

/**
 * WorldCreation 编辑器子系统
 * 为 Prefab 模板库、Blueprint/Editor Utility Widget、UE Python API 及未来 AI/MCP 白盒管线提供统一可撤销 API
 */
UCLASS()
class WORLDCREATIONEDITOR_API UWorldCreationSubsystem : public UEditorSubsystem
{
	GENERATED_BODY()

public:
	// === JSON 蓝图 & Prefab 模板导入导出 ===

	/** 将指定白盒构件列表序列化为 v1.3 JSON 字符串（bNormalizeOrigin=true 时自动平移至局部原点便于作为 Prefab 复用） */
	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Blueprint")
	bool ExportActorsToJson(const TArray<AActor*>& Actors, bool bNormalizeOrigin, FString& OutJsonString) const;

	/** 将当前编辑器关卡中全部 WorldCreation 构件导出为 JSON 字符串 */
	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Blueprint")
	bool ExportLevelToJson(FString& OutJsonString) const;

	/** 将指定白盒构件保存为本地 .json 模板文件 */
	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Blueprint")
	bool SaveActorsToJsonFile(const TArray<AActor*>& Actors, const FString& FilePath, bool bNormalizeOrigin) const;

	/** 从 JSON 字符串在当前关卡中导入/生成完整可编辑白盒构件（单事务支持 Ctrl+Z 撤回） */
	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Blueprint")
	TArray<AActor*> ImportBlueprintFromJson(
		const FString& JsonString,
		FVector Offset = FVector::ZeroVector,
		float YawDegrees = 0.0f,
		int32 FloorLevelOffset = 0);

	/** 从本地 .json 文件导入白盒模板或完整关卡 */
	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Blueprint")
	TArray<AActor*> ImportBlueprintFromJsonFile(
		const FString& FilePath,
		FVector Offset = FVector::ZeroVector,
		float YawDegrees = 0.0f,
		int32 FloorLevelOffset = 0);

	// === 原子化构件创建 API（支持 Python / AI / Blueprint 直接调用） ===

	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Create")
	AWorldCreationWallActor* CreateWall(const FWallParameters& Params, const FString& Label = TEXT("Wall"));

	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Create")
	bool AddWallOpening(AWorldCreationWallActor* Wall, const FWallOpening& Opening);

	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Create")
	AWorldCreationFloorActor* CreateFloor(const TArray<FVector>& Vertices, const FFloorParameters& Params, const FString& Label = TEXT("Floor"));

	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Create")
	AWorldCreationStairActor* CreateStair(const FStairParameters& Params, const FString& Label = TEXT("Stair"));

	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Create")
	AWorldCreationRampActor* CreateRamp(const FRampParameters& Params, const FString& Label = TEXT("Ramp"));

	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Create")
	AWorldCreationBlockActor* CreateBlock(const FBlockParameters& Params, const FString& Label = TEXT("Block"));

	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Create")
	AWorldCreationRailingActor* CreateRailing(const FRailingParameters& Params, const FString& Label = TEXT("Railing"));

	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Create")
	AWorldCreationRoofActor* CreateRoof(const TArray<FVector>& BaseVertices, const FRoofParameters& Params, const FString& Label = TEXT("Roof"));

	// === 建筑拓扑求解与烘焙 API ===

	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Solver")
	TArray<AWorldCreationFloorActor*> GenerateSlabsFromClosedWalls(int32 FloorLevel, float WorkPlaneZ, float SlabThickness, bool bIsCeiling);

	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Solver")
	TArray<AWorldCreationRoofActor*> GenerateRoofsFromClosedWalls(int32 FloorLevel, float WorkPlaneZ, const FRoofParameters& TemplateParams, bool bAutoFitWalls = true);

	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Solver")
	int32 FitWallsToRoof(AWorldCreationRoofActor* RoofActor);

	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Solver")
	AWorldCreationFloorActor* CutStairwellHole(AActor* StairOrRampActor, float MarginCm = 15.0f);

	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Solver")
	TArray<AWorldCreationRailingActor*> GenerateRailingsForStairOrRamp(AActor* StairOrRampActor, float RailingHeight = 105.0f);

	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Bake")
	TArray<UStaticMesh*> BakeLevelToStaticMeshes(const FWorldCreationBakeOptions& Options, FString& OutStatusMessage);

	// === 白盒关卡自动体检（输出结构化报告 + JSON，便于人工排查或 AI 闭环修正） ===

	UFUNCTION(BlueprintCallable, Category = "WorldCreation|Validate")
	FWorldCreationValidationReport ValidateLevelLayout(FString& OutReportJson) const;

protected:
	static UWorld* GetEditorWorld();
	static FString MaterialToPathString(const TObjectPtr<UMaterialInterface>& Mat);
	static UMaterialInterface* LoadMaterialFromPathString(const FString& PathStr);
	static void AssignFolderIfEnabled(AActor* Actor);
};
