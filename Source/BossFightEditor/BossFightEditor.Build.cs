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
			"AssetRegistry",
			"AnimGraph",
			"AnimGraphRuntime",
			"BlueprintGraph",
			"AnimationModifiers",
			"AnimationBlueprintLibrary",
			"GameplayCameras",
			"Persona",
			"SkeletalMeshEditor",
			"BossFight"
		});
	}
}
