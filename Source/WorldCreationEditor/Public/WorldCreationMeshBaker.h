// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class UWorld;
class UStaticMesh;
class UProceduralMeshComponent;

struct WORLDCREATIONEDITOR_API FWorldCreationBakeOptions
{
	/** 资产名称建议 */
	FString DefaultAssetName = TEXT("SM_Whitebox");

	/** 烘焙后是否就地生成 StaticMeshActor 并替换原白盒 Actor（支持 Ctrl+Z 撤回） */
	bool bReplaceOriginalActors = false;

	/** 是否弹窗选择资产保存路径（false 时直接使用 ExplicitPackagePath） */
	bool bPromptForAssetPath = true;

	/** 非弹窗模式下的目标包路径（例如 /Game/Whitebox/SM_Room） */
	FString ExplicitPackagePath;
};

/**
 * 白盒构件 StaticMesh 烘焙器 - 基于 FMeshDescription 支持单构件烘焙与多构件合并导出
 */
class WORLDCREATIONEDITOR_API FWorldCreationMeshBaker
{
public:
	/** 获取 WorldCreation 建筑 Actor 对应的 ProceduralMeshComponent */
	static UProceduralMeshComponent* GetBuildActorProceduralMesh(const AActor* Actor);

	/** 收集当前关卡中全部非临时 WorldCreation 建筑 Actor */
	static TArray<AActor*> GatherAllWorldCreationActors(UWorld* World);

	/**
	 * 将指定建筑 Actor 列表烘焙/合并为一个 UStaticMesh 资产
	 * 保留世界比例 UV0、自动生成 Lightmap UV1、多材质槽与合并后的简单凸包碰撞
	 */
	static UStaticMesh* BakeActorsToStaticMesh(
		UWorld* World,
		const TArray<AActor*>& Actors,
		const FWorldCreationBakeOptions& Options,
		FString* OutErrorMessage = nullptr);
};
