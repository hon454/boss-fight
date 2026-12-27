using UnrealBuildTool;

public class BossFightTuning : ModuleRules
{
	public BossFightTuning(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });

		PrivateDependencyModuleNames.AddRange(new string[] {
			"AIModule",
			"ApplicationCore",
			"BossFight",
			"CommonInput",
			"CommonUI",
			"EnhancedInput",
			"GameplayAbilities",
			"GameplayStateTreeModule",
			"GameplayTags",
			"InputCore",
			"Json",
			"ModelViewViewModel",
			"Slate",
			"SlateCore",
			"SlateIM",
			"UMG"
		});
	}
}
