// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationModule.h"
#include "WorldCreationEditorModeCommands.h"

#define LOCTEXT_NAMESPACE "WorldCreationModule"

void FWorldCreationModule::StartupModule()
{
	// This code will execute after your module is loaded into memory; the exact timing is specified in the .uplugin file per-module

	FWorldCreationEditorModeCommands::Register();
}

void FWorldCreationModule::ShutdownModule()
{
	// This function may be called during shutdown to clean up your module.  For modules that support dynamic reloading,
	// we call this function before unloading the module.

	FWorldCreationEditorModeCommands::Unregister();
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FWorldCreationModule, WorldCreation)