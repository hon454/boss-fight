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
			"Slate"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"BossFight",
			"BossFight/Variant_Platforming",
			"BossFight/Variant_Platforming/Animation",
			"BossFight/Variant_Combat",
			"BossFight/Variant_Combat/AI",
			"BossFight/Variant_Combat/Animation",
			"BossFight/Variant_Combat/Gameplay",
			"BossFight/Variant_Combat/Interfaces",
			"BossFight/Variant_Combat/UI",
			"BossFight/Variant_SideScrolling",
			"BossFight/Variant_SideScrolling/AI",
			"BossFight/Variant_SideScrolling/Gameplay",
			"BossFight/Variant_SideScrolling/Interfaces",
			"BossFight/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
