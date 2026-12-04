// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationEditorModule.h"
#include "WorldCreationEditorModeCommands.h"
#include "WorldCreationStyle.h"

#define LOCTEXT_NAMESPACE "WorldCreationEditorModule"

void FWorldCreationEditorModule::StartupModule()
{
	FWorldCreationStyle::Initialize();
	FWorldCreationStyle::ReloadTextures();
	FWorldCreationEditorModeCommands::Register();
}

void FWorldCreationEditorModule::ShutdownModule()
{
	FWorldCreationEditorModeCommands::Unregister();
	FWorldCreationStyle::Shutdown();
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FWorldCreationEditorModule, WorldCreationEditor)
