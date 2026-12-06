// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationMaterialFactory.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

const TCHAR* FWorldCreationMaterialFactory::PaletteFolderPath = TEXT("/Game/WorldCreation/Materials");

bool FWorldCreationMaterialFactory::SaveAssetPackage(UPackage* Package, UObject* Asset)
{
	if (!Package || !Asset)
	{
		return false;
	}

	Package->MarkPackageDirty();
	FAssetRegistryModule::AssetCreated(Asset);

	FString PackageFilename;
	if (!FPackageName::TryConvertLongPackageNameToFilename(
		Package->GetName(), PackageFilename, FPackageName::GetAssetPackageExtension()))
	{
		return false;
	}

	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	SaveArgs.Error = GError;
	return UPackage::SavePackage(Package, Asset, *PackageFilename, SaveArgs);
}

UTexture2D* FWorldCreationMaterialFactory::EnsureMetricGridTexture()
{
	const FString PackageName = FString(PaletteFolderPath) / TEXT("T_WC_MetricGrid");
	const FString ObjectPath = PackageName + TEXT(".T_WC_MetricGrid");

	if (UTexture2D* Existing = LoadObject<UTexture2D>(nullptr, *ObjectPath))
	{
		return Existing;
	}

	UPackage* Package = CreatePackage(*PackageName);
	if (!Package) return nullptr;

	UTexture2D* Tex = NewObject<UTexture2D>(Package, FName(TEXT("T_WC_MetricGrid")), RF_Public | RF_Standalone);
	if (!Tex) return nullptr;

	constexpr int32 Size = 512;
	TArray<uint8> Pixels;
	Pixels.SetNumUninitialized(Size * Size * 4);

	for (int32 Y = 0; Y < Size; ++Y)
	{
		for (int32 X = 0; X < Size; ++X)
		{
			// 50cm 象限微棋盘底色（1 tile = 100cm）
			const bool bQuadAlt = ((X >= Size / 2) ^ (Y >= Size / 2));
			uint8 Val = bQuadAlt ? 222 : 234;

			// 10cm 细分刻度线（每 51.2 px）
			const float CellX = FMath::Fmod(static_cast<float>(X), static_cast<float>(Size) / 10.0f);
			const float CellY = FMath::Fmod(static_cast<float>(Y), static_cast<float>(Size) / 10.0f);
			if (CellX < 1.5f || CellY < 1.5f)
			{
				Val = 194;
			}

			// 50cm 半米中线
			if (FMath::Abs(X - Size / 2) <= 1 || FMath::Abs(Y - Size / 2) <= 1)
			{
				Val = 148;
			}

			// 1m 外边框粗线
			if (X < 3 || Y < 3 || X >= Size - 2 || Y >= Size - 2)
			{
				Val = 90;
			}

			const int32 Idx = (Y * Size + X) * 4;
			Pixels[Idx + 0] = Val; // B
			Pixels[Idx + 1] = Val; // G
			Pixels[Idx + 2] = Val; // R
			Pixels[Idx + 3] = 255; // A
		}
	}

	Tex->Source.Init(Size, Size, 1, 1, TSF_BGRA8, Pixels.GetData());
	Tex->SRGB = true;
	Tex->CompressionSettings = TC_Default;
	Tex->MipGenSettings = TMGS_FromTextureGroup;
	Tex->AddressX = TA_Wrap;
	Tex->AddressY = TA_Wrap;
	Tex->UpdateResource();
	Tex->PostEditChange();

	SaveAssetPackage(Package, Tex);
	return Tex;
}

UMaterial* FWorldCreationMaterialFactory::EnsureMasterGridMaterial(UTexture2D* GridTexture)
{
	const FString PackageName = FString(PaletteFolderPath) / TEXT("M_WC_WhiteboxMaster");
	const FString ObjectPath = PackageName + TEXT(".M_WC_WhiteboxMaster");

	if (UMaterial* Existing = LoadObject<UMaterial>(nullptr, *ObjectPath))
	{
		return Existing;
	}

	UPackage* Package = CreatePackage(*PackageName);
	if (!Package) return nullptr;

	UMaterial* Mat = NewObject<UMaterial>(Package, FName(TEXT("M_WC_WhiteboxMaster")), RF_Public | RF_Standalone);
	if (!Mat) return nullptr;

	UMaterialEditorOnlyData* EditorData = Mat->GetEditorOnlyData();
	if (!EditorData) return nullptr;

	Mat->BlendMode = BLEND_Opaque;
	Mat->SetShadingModel(MSM_DefaultLit);

	UMaterialExpressionTextureSample* TexExpr = NewObject<UMaterialExpressionTextureSample>(Mat);
	TexExpr->Texture = GridTexture;
	TexExpr->SamplerType = SAMPLERTYPE_Color;
	TexExpr->MaterialExpressionEditorX = -450;
	TexExpr->MaterialExpressionEditorY = -120;
	EditorData->ExpressionCollection.Expressions.Add(TexExpr);

	UMaterialExpressionVectorParameter* ColorParam = NewObject<UMaterialExpressionVectorParameter>(Mat);
	ColorParam->ParameterName = FName(TEXT("BaseColor"));
	ColorParam->DefaultValue = FLinearColor(0.85f, 0.85f, 0.85f, 1.0f);
	ColorParam->MaterialExpressionEditorX = -450;
	ColorParam->MaterialExpressionEditorY = 120;
	EditorData->ExpressionCollection.Expressions.Add(ColorParam);

	UMaterialExpressionMultiply* MulExpr = NewObject<UMaterialExpressionMultiply>(Mat);
	MulExpr->A.Expression = TexExpr;
	MulExpr->B.Expression = ColorParam;
	MulExpr->MaterialExpressionEditorX = -180;
	MulExpr->MaterialExpressionEditorY = 0;
	EditorData->ExpressionCollection.Expressions.Add(MulExpr);

	UMaterialExpressionScalarParameter* RoughParam = NewObject<UMaterialExpressionScalarParameter>(Mat);
	RoughParam->ParameterName = FName(TEXT("Roughness"));
	RoughParam->DefaultValue = 0.78f;
	RoughParam->MaterialExpressionEditorX = -180;
	RoughParam->MaterialExpressionEditorY = 180;
	EditorData->ExpressionCollection.Expressions.Add(RoughParam);

	EditorData->BaseColor.Expression = MulExpr;
	EditorData->Roughness.Expression = RoughParam;

	Mat->PreEditChange(nullptr);
	Mat->PostEditChange();

	SaveAssetPackage(Package, Mat);
	return Mat;
}

UMaterial* FWorldCreationMaterialFactory::EnsureGlassMaterial()
{
	const FString PackageName = FString(PaletteFolderPath) / TEXT("M_WC_Glass");
	const FString ObjectPath = PackageName + TEXT(".M_WC_Glass");

	if (UMaterial* Existing = LoadObject<UMaterial>(nullptr, *ObjectPath))
	{
		return Existing;
	}

	UPackage* Package = CreatePackage(*PackageName);
	if (!Package) return nullptr;

	UMaterial* Mat = NewObject<UMaterial>(Package, FName(TEXT("M_WC_Glass")), RF_Public | RF_Standalone);
	if (!Mat) return nullptr;

	UMaterialEditorOnlyData* EditorData = Mat->GetEditorOnlyData();
	if (!EditorData) return nullptr;

	Mat->BlendMode = BLEND_Translucent;
	Mat->TwoSided = true;
	Mat->SetShadingModel(MSM_DefaultLit);

	UMaterialExpressionVectorParameter* ColorParam = NewObject<UMaterialExpressionVectorParameter>(Mat);
	ColorParam->ParameterName = FName(TEXT("GlassColor"));
	ColorParam->DefaultValue = FLinearColor(0.55f, 0.78f, 0.94f, 1.0f);
	EditorData->ExpressionCollection.Expressions.Add(ColorParam);

	UMaterialExpressionScalarParameter* OpacityParam = NewObject<UMaterialExpressionScalarParameter>(Mat);
	OpacityParam->ParameterName = FName(TEXT("Opacity"));
	OpacityParam->DefaultValue = 0.34f;
	EditorData->ExpressionCollection.Expressions.Add(OpacityParam);

	UMaterialExpressionScalarParameter* RoughParam = NewObject<UMaterialExpressionScalarParameter>(Mat);
	RoughParam->ParameterName = FName(TEXT("Roughness"));
	RoughParam->DefaultValue = 0.12f;
	EditorData->ExpressionCollection.Expressions.Add(RoughParam);

	EditorData->BaseColor.Expression = ColorParam;
	EditorData->Opacity.Expression = OpacityParam;
	EditorData->Roughness.Expression = RoughParam;

	Mat->PreEditChange(nullptr);
	Mat->PostEditChange();

	SaveAssetPackage(Package, Mat);
	return Mat;
}

UMaterialInterface* FWorldCreationMaterialFactory::EnsureColorInstance(
	UMaterial* MasterMat,
	const FString& AssetName,
	const FLinearColor& BaseColor,
	float Roughness)
{
	if (!MasterMat) return nullptr;

	const FString PackageName = FString(PaletteFolderPath) / AssetName;
	const FString ObjectPath = PackageName + TEXT(".") + AssetName;

	if (UMaterialInstanceConstant* Existing = LoadObject<UMaterialInstanceConstant>(nullptr, *ObjectPath))
	{
		return Existing;
	}

	UPackage* Package = CreatePackage(*PackageName);
	if (!Package) return nullptr;

	UMaterialInstanceConstant* MIC = NewObject<UMaterialInstanceConstant>(Package, FName(*AssetName), RF_Public | RF_Standalone);
	if (!MIC) return nullptr;

	MIC->SetParentEditorOnly(MasterMat);
	MIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("BaseColor")), BaseColor);
	MIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Roughness")), Roughness);
	MIC->PreEditChange(nullptr);
	MIC->PostEditChange();

	SaveAssetPackage(Package, MIC);
	return MIC;
}

bool FWorldCreationMaterialFactory::EnsureWhiteboxPalette(FWorldCreationMaterialPalette& OutPalette, FString* OutStatusMsg)
{
	UTexture2D* GridTex = EnsureMetricGridTexture();
	UMaterial* MasterMat = EnsureMasterGridMaterial(GridTex);
	if (!MasterMat)
	{
		if (OutStatusMsg) *OutStatusMsg = TEXT("生成白盒主材质失败");
		return false;
	}

	OutPalette.Wall = EnsureColorInstance(MasterMat, TEXT("MI_WC_Wall"), FLinearColor(0.88f, 0.86f, 0.82f, 1.0f), 0.80f);
	OutPalette.WallOuter = EnsureColorInstance(MasterMat, TEXT("MI_WC_WallOuter"), FLinearColor(0.62f, 0.65f, 0.70f, 1.0f), 0.82f);
	OutPalette.Floor = EnsureColorInstance(MasterMat, TEXT("MI_WC_Floor"), FLinearColor(0.48f, 0.50f, 0.54f, 1.0f), 0.78f);
	OutPalette.StairRamp = EnsureColorInstance(MasterMat, TEXT("MI_WC_StairRamp"), FLinearColor(0.86f, 0.72f, 0.44f, 1.0f), 0.72f);
	OutPalette.CoverBlock = EnsureColorInstance(MasterMat, TEXT("MI_WC_CoverBlock"), FLinearColor(0.82f, 0.48f, 0.28f, 1.0f), 0.76f);
	OutPalette.Railing = EnsureColorInstance(MasterMat, TEXT("MI_WC_Railing"), FLinearColor(0.38f, 0.54f, 0.68f, 1.0f), 0.55f);
	OutPalette.Frame = EnsureColorInstance(MasterMat, TEXT("MI_WC_Frame"), FLinearColor(0.28f, 0.26f, 0.25f, 1.0f), 0.62f);
	OutPalette.Glass = EnsureGlassMaterial();

	if (OutStatusMsg)
	{
		*OutStatusMsg = FString::Printf(TEXT("已就绪白盒刻度材质包：%s"), PaletteFolderPath);
	}
	return OutPalette.IsValid();
}
