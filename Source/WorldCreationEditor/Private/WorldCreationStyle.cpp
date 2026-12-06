// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationStyle.h"
#include "Framework/Application/SlateApplication.h"
#include "Interfaces/IPluginManager.h"
#include "Styling/SlateStyleMacros.h"
#include "Styling/SlateStyleRegistry.h"

#define RootToContentDir Style->RootToContentDir

TSharedPtr<FSlateStyleSet> FWorldCreationStyle::StyleInstance = nullptr;

void FWorldCreationStyle::Initialize()
{
	if (!StyleInstance.IsValid())
	{
		StyleInstance = Create();
		FSlateStyleRegistry::RegisterSlateStyle(*StyleInstance);
	}
}

void FWorldCreationStyle::Shutdown()
{
	if (StyleInstance.IsValid())
	{
		FSlateStyleRegistry::UnRegisterSlateStyle(*StyleInstance);
		ensure(StyleInstance.IsUnique());
		StyleInstance.Reset();
	}
}

FName FWorldCreationStyle::GetStyleSetName()
{
	static FName StyleSetName(TEXT("WorldCreationStyle"));
	return StyleSetName;
}

TSharedRef<FSlateStyleSet> FWorldCreationStyle::Create()
{
	TSharedRef<FSlateStyleSet> Style = MakeShareable(new FSlateStyleSet(GetStyleSetName()));

	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("WorldCreation"));
	if (Plugin.IsValid())
	{
		Style->SetContentRoot(Plugin->GetBaseDir() / TEXT("Resources"));
	}

	const FVector2D Icon20x20(20.0f, 20.0f);
	const FVector2D Icon40x40(40.0f, 40.0f);

	// 编辑器模式图标
	Style->Set("WorldCreation.ModeIcon", new IMAGE_BRUSH(TEXT("Icon128"), Icon40x40));
	Style->Set("WorldCreation.ModeIcon.Small", new IMAGE_BRUSH(TEXT("Icon128"), Icon20x20));

	// 8 大工具 SVG 图标（匹配 FWorldCreationEditorModeCommands 上下文名 "WorldCreationEditorMode"）
	Style->Set("WorldCreationEditorMode.SelectTool", new IMAGE_BRUSH_SVG(TEXT("Icons/SelectTool"), Icon20x20));
	Style->Set("WorldCreationEditorMode.WallTool", new IMAGE_BRUSH_SVG(TEXT("Icons/WallTool"), Icon20x20));
	Style->Set("WorldCreationEditorMode.FloorTool", new IMAGE_BRUSH_SVG(TEXT("Icons/FloorTool"), Icon20x20));
	Style->Set("WorldCreationEditorMode.StairTool", new IMAGE_BRUSH_SVG(TEXT("Icons/StairTool"), Icon20x20));
	Style->Set("WorldCreationEditorMode.RampTool", new IMAGE_BRUSH_SVG(TEXT("Icons/RampTool"), Icon20x20));
	Style->Set("WorldCreationEditorMode.BlockTool", new IMAGE_BRUSH_SVG(TEXT("Icons/BlockTool"), Icon20x20));
	Style->Set("WorldCreationEditorMode.RailingTool", new IMAGE_BRUSH_SVG(TEXT("Icons/RailingTool"), Icon20x20));
	Style->Set("WorldCreationEditorMode.RoofTool", new IMAGE_BRUSH_SVG(TEXT("Icons/RoofTool"), Icon20x20));
	Style->Set("WorldCreationEditorMode.ReferenceTool", new IMAGE_BRUSH_SVG(TEXT("Icons/ReferenceTool"), Icon20x20));

	return Style;
}

void FWorldCreationStyle::ReloadTextures()
{
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().GetRenderer()->ReloadTextureResources();
	}
}

const ISlateStyle& FWorldCreationStyle::Get()
{
	return *StyleInstance;
}

#undef RootToContentDir
