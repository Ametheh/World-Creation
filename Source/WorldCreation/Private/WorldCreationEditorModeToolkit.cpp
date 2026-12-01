// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationEditorModeToolkit.h"
#include "Engine/Selection.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "IDetailsView.h"
#include "EditorModeManager.h"

#define LOCTEXT_NAMESPACE "WorldCreationEditorModeToolkit"

FWorldCreationEditorModeToolkit::FWorldCreationEditorModeToolkit()
{
}

void FWorldCreationEditorModeToolkit::Init(const TSharedPtr<IToolkitHost>& InitToolkitHost, TWeakObjectPtr<UEdMode> InOwningMode)
{
	FModeToolkit::Init(InitToolkitHost, InOwningMode);
}

void FWorldCreationEditorModeToolkit::GetToolPaletteNames(TArray<FName>& PaletteNames) const
{
	PaletteNames.Add(NAME_Default);
}

FName FWorldCreationEditorModeToolkit::GetToolkitFName() const
{
	return FName("WorldCreationEditorMode");
}

FText FWorldCreationEditorModeToolkit::GetBaseToolkitName() const
{
	return LOCTEXT("DisplayName", "World Creation");
}

#undef LOCTEXT_NAMESPACE
