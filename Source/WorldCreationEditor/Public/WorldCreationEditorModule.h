// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "Modules/ModuleManager.h"

/**
 * WorldCreation Editor Module - hosts editor mode, interactive tools, reference overlay, and StaticMesh baker.
 */
class FWorldCreationEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
