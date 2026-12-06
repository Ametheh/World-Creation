// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "WorldCreationMeshBaker.generated.h"

class AActor;
class UWorld;
class UStaticMesh;
class UProceduralMeshComponent;

/**
 * 烘焙资产分组模式
 */
UENUM(BlueprintType)
enum class EWorldCreationBakeGrouping : uint8
{
	SingleMerged   UMETA(DisplayName = "合并为单个资产"),
	ByFloor        UMETA(DisplayName = "按楼层分组导出"),
	ByActorType    UMETA(DisplayName = "按构件类型分组导出"),
	ByFloorAndType UMETA(DisplayName = "按楼层与类型细分导出")
};

/**
 * 烘焙静态网格碰撞模式
 */
UENUM(BlueprintType)
enum class EWorldCreationBakeCollisionMode : uint8
{
	SimpleConvex    UMETA(DisplayName = "简单凸包碰撞 (推荐)"),
	ComplexAsSimple UMETA(DisplayName = "复杂网格精确碰撞"),
	NoCollision     UMETA(DisplayName = "无碰撞")
};

USTRUCT(BlueprintType)
struct WORLDCREATIONEDITOR_API FWorldCreationBakeOptions
{
	GENERATED_BODY()

	/** 资产名称建议 / 分组前缀 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bake")
	FString DefaultAssetName = TEXT("SM_Whitebox");

	/** 分组策略 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bake")
	EWorldCreationBakeGrouping Grouping = EWorldCreationBakeGrouping::SingleMerged;

	/** 是否为烘焙后的 StaticMesh 启用 Nanite */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bake")
	bool bEnableNanite = false;

	/** 碰撞生成策略 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bake")
	EWorldCreationBakeCollisionMode CollisionMode = EWorldCreationBakeCollisionMode::SimpleConvex;

	/** 烘焙后是否就地生成 StaticMeshActor 并替换原白盒 Actor（支持 Ctrl+Z 撤回） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bake")
	bool bReplaceOriginalActors = false;

	/** 是否弹窗选择资产保存路径（false 时直接使用 ExplicitPackagePath） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bake")
	bool bPromptForAssetPath = true;

	/** 非弹窗模式下的目标包路径（例如 /Game/Whitebox/SM_Room，分组模式下作为路径前缀） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bake")
	FString ExplicitPackagePath;
};

/**
 * 白盒构件 StaticMesh 烘焙器 - 基于 FMeshDescription 支持单构件、分组批量导出与 Nanite 配置
 */
class WORLDCREATIONEDITOR_API FWorldCreationMeshBaker
{
public:
	/** 获取 WorldCreation 建筑 Actor 对应的 ProceduralMeshComponent（含屋顶等全部 7 类构件） */
	static UProceduralMeshComponent* GetBuildActorProceduralMesh(const AActor* Actor);

	/** 获取构件类型英文后缀（Walls / Floors / Stairs / Ramps / Blocks / Railings / Roofs） */
	static FString GetActorTypeTag(const AActor* Actor);

	/** 收集当前关卡中全部非临时 WorldCreation 建筑 Actor */
	static TArray<AActor*> GatherAllWorldCreationActors(UWorld* World);

	/**
	 * 将指定建筑 Actor 列表烘焙/合并为一个 UStaticMesh 资产
	 * 保留世界比例 UV0、自动生成 Lightmap UV1、多材质槽、碰撞与可选 Nanite
	 */
	static UStaticMesh* BakeActorsToStaticMesh(
		UWorld* World,
		const TArray<AActor*>& Actors,
		const FWorldCreationBakeOptions& Options,
		FString* OutErrorMessage = nullptr);

	/**
	 * 按 Options.Grouping 对 Actor 分组并批量烘焙为一个或多个 UStaticMesh 资产
	 * 整次操作（包括可选替换原白盒）包裹在统一事务中
	 */
	static TArray<UStaticMesh*> BakeActorsGrouped(
		UWorld* World,
		const TArray<AActor*>& Actors,
		const FWorldCreationBakeOptions& Options,
		FString* OutStatusMessage = nullptr);
};
