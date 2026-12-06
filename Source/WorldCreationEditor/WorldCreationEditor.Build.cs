// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class WorldCreationEditor : ModuleRules
{
	public WorldCreationEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"EditorSubsystem",
				"WorldCreation"
			}
		);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"CoreUObject",
				"Engine",
				"Slate",
				"SlateCore",
				"InputCore",
				"EditorFramework",
				"EditorStyle",
				"UnrealEd",
				"LevelEditor",
				"InteractiveToolsFramework",
				"EditorInteractiveToolsFramework",
				"ProceduralMeshComponent",
				"DesktopPlatform",
				"MeshDescription",
				"StaticMeshDescription",
				"AssetRegistry",
				"AssetTools",
				"Projects",
				"DeveloperSettings",
				"Json",
				"JsonUtilities"
			}
		);
	}
}
