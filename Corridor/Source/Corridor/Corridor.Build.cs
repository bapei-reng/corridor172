// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Corridor : ModuleRules
{
	public Corridor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate", "SlateCore", "ProceduralMeshComponent"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "RenderCore", "Eigen" });

		PublicIncludePaths.Add("Corridor");
	}
}
