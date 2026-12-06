// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class UMaterial;
class UTexture2D;

/**
 * WorldCreation 预置白盒刻度材质方案（持久化至 /Game/WorldCreation/Materials/）
 */
struct WORLDCREATIONEDITOR_API FWorldCreationMaterialPalette
{
	UMaterialInterface* Wall = nullptr;
	UMaterialInterface* WallOuter = nullptr;
	UMaterialInterface* Floor = nullptr;
	UMaterialInterface* StairRamp = nullptr;
	UMaterialInterface* CoverBlock = nullptr;
	UMaterialInterface* Railing = nullptr;
	UMaterialInterface* Frame = nullptr;
	UMaterialInterface* Glass = nullptr;

	bool IsValid() const { return Wall != nullptr && Floor != nullptr; }
};

/**
 * 纯代码白盒刻度材质资产生成器：
 * - 保持插件零二进制资产（CanContainContent: false）
 * - 首次调用时自动在项目 /Game/WorldCreation/Materials/ 生成 1m/50cm/10cm 世界比例网格纹理、主材质与分构件着色材质实例
 * - 所有生成资产均持久化为真实 .uasset，100% 兼容 StaticMesh 烘焙与 Shipping 打包
 */
class WORLDCREATIONEDITOR_API FWorldCreationMaterialFactory
{
public:
	static const TCHAR* PaletteFolderPath;

	/** 加载或按需生成全套白盒刻度材质资产 */
	static bool EnsureWhiteboxPalette(FWorldCreationMaterialPalette& OutPalette, FString* OutStatusMsg = nullptr);

private:
	static UTexture2D* EnsureMetricGridTexture();
	static UMaterial* EnsureMasterGridMaterial(UTexture2D* GridTexture);
	static UMaterial* EnsureGlassMaterial();
	static UMaterialInterface* EnsureColorInstance(
		UMaterial* MasterMat,
		const FString& AssetName,
		const FLinearColor& BaseColor,
		float Roughness);
	static bool SaveAssetPackage(UPackage* Package, UObject* Asset);
};
