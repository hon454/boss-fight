#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Editor.h"
#include "EditorValidatorSubsystem.h"
#include "Validation/BFAssetRules.h"
#include "Validation/BFAssetRulesValidator.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFAssetRuleFunctionsTest, "BossFight.Assets.RuleFunctions",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFAssetPrefixTableTest, "BossFight.Assets.PrefixTable",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFProjectAssetsTest, "BossFight.Assets.ProjectAssets",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFAssetValidatorRunsTest, "BossFight.Assets.ValidatorRuns",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFAssetRuleFunctionsTest::RunTest(const FString& Parameters)
{
	using namespace BFAssetRules;

	TestTrue(TEXT("A project asset is checked"), IsCheckedPackage(TEXT("/Game/_BossFight/Player/BP_Player")));
	TestFalse(TEXT("A Scratch asset is not checked"), IsCheckedPackage(TEXT("/Game/_BossFight/Scratch/M_Test")));
	TestTrue(TEXT("A folder that only starts like Scratch is checked"), IsCheckedPackage(TEXT("/Game/_BossFight/ScratchMarks/M_Test")));
	TestFalse(TEXT("A Fab asset is not checked"), IsCheckedPackage(TEXT("/Game/Fab/Dragon/SK_Dragon")));

	TestTrue(TEXT("Scratch is temporary"), IsTemporaryPackage(TEXT("/Game/_BossFight/Scratch/M_Test")));
	TestTrue(TEXT("Variant_Combat is temporary"), IsTemporaryPackage(TEXT("/Game/Variant_Combat/Anims/AM_Test")));
	TestTrue(TEXT("ThirdPerson is temporary"), IsTemporaryPackage(TEXT("/Game/ThirdPerson/Lvl_ThirdPerson")));
	TestTrue(TEXT("LevelPrototyping is temporary"), IsTemporaryPackage(TEXT("/Game/LevelPrototyping/Meshes/SM_Cube")));
	TestFalse(TEXT("A folder that only starts like ThirdPerson is not temporary"), IsTemporaryPackage(TEXT("/Game/ThirdPersonKit/SM_Cube")));
	TestFalse(TEXT("A Fab asset is not temporary"), IsTemporaryPackage(TEXT("/Game/Fab/Dragon/SK_Dragon")));

	TestTrue(TEXT("A C++ module is ignored"), IsIgnoredReference(TEXT("/Script/Engine")));
	TestTrue(TEXT("The transient package is ignored"), IsIgnoredReference(TEXT("/Engine/Transient")));
	TestFalse(TEXT("An engine asset is not ignored"), IsIgnoredReference(TEXT("/Engine/TransientMaterials/M_Test")));

	const TCHAR* const Skeleton = TEXT("/Game/_BossFight/Player/Mesh/SKEL_DarkKnight");
	const TCHAR* const Quinn = TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn");
	TestTrue(TEXT("The skeleton may reference the missing source mesh"), IsAllowedBrokenReference(Skeleton, Quinn));
	TestFalse(TEXT("The skeleton may not reference another missing asset"), IsAllowedBrokenReference(Skeleton, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Other")));
	TestFalse(TEXT("Another asset may not reference the missing source mesh"), IsAllowedBrokenReference(TEXT("/Game/_BossFight/Player/BP_Player"), Quinn));

	const FTopLevelAssetPath Object(TEXT("/Script/CoreUObject"), TEXT("Object"));
	const FTopLevelAssetPath DataAsset(TEXT("/Script/Engine"), TEXT("DataAsset"));
	const FTopLevelAssetPath InputAction(TEXT("/Script/EnhancedInput"), TEXT("InputAction"));
	const FTopLevelAssetPath Blueprint(TEXT("/Script/Engine"), TEXT("Blueprint"));
	const FTopLevelAssetPath DerivedBlueprint(TEXT("/Script/Test"), TEXT("DerivedBlueprint"));
	const FTopLevelAssetPath Ability(TEXT("/Script/GameplayAbilities"), TEXT("GameplayAbility"));
	TestEqual(TEXT("The nearest class decides"), FindRequiredPrefix({ InputAction, DataAsset, Object }, {}), TEXT("IA_"));
	TestEqual(TEXT("A child of DataAsset"), FindRequiredPrefix({ DerivedBlueprint, DataAsset, Object }, {}), TEXT("DA_"));
	TestEqual(TEXT("A class outside the table"), FindRequiredPrefix({ Object }, {}), TEXT(""));
	TestEqual(TEXT("No class"), FindRequiredPrefix({}, {}), TEXT(""));
	TestEqual(TEXT("A plain blueprint"), FindRequiredPrefix({ Blueprint, Object }, { Object }), TEXT("BP_"));
	TestEqual(TEXT("An ability blueprint"), FindRequiredPrefix({ Blueprint, Object }, { Ability, Object }), TEXT("GA_"));
	TestEqual(TEXT("An ability in a derived blueprint class"), FindRequiredPrefix({ DerivedBlueprint, Blueprint, Object }, { Ability, Object }), TEXT("GA_"));
	TestEqual(TEXT("A derived blueprint class outside the table"), FindRequiredPrefix({ DerivedBlueprint, Blueprint, Object }, { Object }), TEXT(""));

	TestTrue(TEXT("The prefix is there"), HasRequiredPrefix(TEXT("MI_Stone"), TEXT("MI_")));
	TestFalse(TEXT("Another prefix"), HasRequiredPrefix(TEXT("MI_Stone"), TEXT("M_")));
	TestFalse(TEXT("The prefix in another case"), HasRequiredPrefix(TEXT("mi_Stone"), TEXT("MI_")));
	TestTrue(TEXT("No prefix is needed"), HasRequiredPrefix(TEXT("Arena"), TEXT("")));
	return true;
}

bool FBFAssetPrefixTableTest::RunTest(const FString& Parameters)
{
	const auto TestClassesExist = [this](TConstArrayView<FBFAssetPrefix> Prefixes)
	{
		for (const FBFAssetPrefix& Entry : Prefixes)
		{
			TestNotNull(*FString::Printf(TEXT("Class %s of prefix %s"), *Entry.Class.ToString(), *Entry.Prefix), FindObject<UClass>(Entry.Class));
		}
	};
	TestClassesExist(BFAssetRules::GetAssetPrefixes());
	TestClassesExist(BFAssetRules::GetBlueprintParentPrefixes());

	const IAssetRegistry& Registry = IAssetRegistry::GetChecked();
	const TArray<FTopLevelAssetPath> MetaSound = BFAssetRules::GetClassLineage(Registry, FTopLevelAssetPath(TEXT("/Script/MetasoundEngine"), TEXT("MetaSoundSource")));
	TestEqual(TEXT("A MetaSound source, which is a child of SoundWave"), BFAssetRules::FindRequiredPrefix(MetaSound, {}), TEXT("MS_"));
	return true;
}

bool FBFProjectAssetsTest::RunTest(const FString& Parameters)
{
	const double StartSeconds = FPlatformTime::Seconds();
	IAssetRegistry& Registry = IAssetRegistry::GetChecked();
	Registry.WaitForCompletion();

	TArray<FAssetData> Assets;
	Registry.GetAssetsByPath(TEXT("/Game/_BossFight"), Assets, true, true);
	int32 CheckedCount = 0;
	for (const FAssetData& Asset : Assets)
	{
		if (!BFAssetRules::IsCheckedPackage(Asset.PackageName.ToString()))
		{
			continue;
		}
		++CheckedCount;
		for (const FText& Error : BFAssetRules::CheckAsset(Registry, Asset))
		{
			AddError(FString::Printf(TEXT("%s: %s"), *Asset.PackageName.ToString(), *Error.ToString()));
		}
	}
	for (const FText& Error : BFAssetRules::FindUnusedExceptions(Registry))
	{
		AddError(Error.ToString());
	}
	TestTrue(TEXT("The registry lists project assets"), CheckedCount > 0);
	AddInfo(FString::Printf(TEXT("Checked %d assets in %.2f s"), CheckedCount, FPlatformTime::Seconds() - StartSeconds));
	return true;
}

bool FBFAssetValidatorRunsTest::RunTest(const FString& Parameters)
{
	const FAssetData Asset = IAssetRegistry::GetChecked().GetAssetByObjectPath(FSoftObjectPath(TEXT("/Game/_BossFight/Player/Mesh/SKEL_DarkKnight.SKEL_DarkKnight")));
	if (!TestTrue(TEXT("The asset exists"), Asset.IsValid()))
	{
		return false;
	}

	FValidateAssetsSettings Settings;
	Settings.bShowIfNoFailures = false;
	Settings.ValidationUsecase = EDataValidationUsecase::Script;
	FValidateAssetsResults Results;
	GEditor->GetEditorSubsystem<UEditorValidatorSubsystem>()->ValidateAssetsWithSettings({ Asset }, Settings, Results);

	const FValidatorStatistics* Statistics = Results.ValidatorStatistics.Find(UBFAssetRulesValidator::StaticClass()->GetClassPathName());
	TestEqual(TEXT("Assets our validator checked"), Statistics ? Statistics->AssetsValidated : 0, 1);
	TestEqual(TEXT("Invalid assets"), Results.NumInvalid, 0);
	return true;
}

#endif
