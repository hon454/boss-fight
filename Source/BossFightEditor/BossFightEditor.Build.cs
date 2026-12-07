using UnrealBuildTool;

public class BossFightEditor : ModuleRules
{
	public BossFightEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateIncludePaths.Add(ModuleDirectory);

		PrivateDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"UnrealEd",
			"AnimGraph",
			"AnimGraphRuntime",
			"BlueprintGraph",
			"AnimationModifiers",
			"AnimationBlueprintLibrary",
			"GameplayCameras",
			"BossFight"
		});
	}
}
