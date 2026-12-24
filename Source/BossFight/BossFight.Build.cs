// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class BossFight : ModuleRules
{
	public BossFight(ReadOnlyTargetRules Target) : base(Target)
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
			"Slate",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"MotionWarping",
			"GameplayCameras",
			"ModelViewViewModel",
			"FieldNotification",
			"CommonUI",
			"CommonInput"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "AnimationCore", "AnimGraphRuntime", "AnimationLocomotionLibraryRuntime", "Niagara", "PhysicsCore", "AudioExtensions", "ProceduralMeshComponent", "LevelSequence", "MovieScene" });

		// Editor automation tests read the dragon body manifest, and the smoke test closes its PIE window.
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("Json");
			PrivateDependencyModuleNames.Add("SlateCore");
			// The controls guide's fit test reads the kit textures' source pixels.
			PrivateDependencyModuleNames.Add("ImageCore");
			// The intro's test reads the camera cuts of the takes.
			PrivateDependencyModuleNames.Add("MovieSceneTracks");
		}

		PublicIncludePaths.AddRange(new string[] {
			"BossFight",
			"BossFight/Variant_Combat",
			"BossFight/Variant_Combat/AI",
			"BossFight/Variant_Combat/Animation",
			"BossFight/Variant_Combat/Gameplay",
			"BossFight/Variant_Combat/Interfaces",
			"BossFight/Variant_Combat/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
