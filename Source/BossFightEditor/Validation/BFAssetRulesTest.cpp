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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFAssetReferenceRulesTest, "BossFight.Assets.ReferenceRules",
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
	TestFalse(TEXT("An unused Fab asset is not checked"), IsCheckedPackage(TEXT("/Game/_Fab/Dragon/SK_Dragon")));
	TestTrue(TEXT("A third-party asset is checked"), IsCheckedPackage(TEXT("/Game/_ThirdParty/Dragon/SK_Dragon")));

	TestTrue(TEXT("A project asset is a project package"), IsProjectPackage(TEXT("/Game/_BossFight/Player/BP_Player")));
	TestFalse(TEXT("A Scratch asset is not a project package"), IsProjectPackage(TEXT("/Game/_BossFight/Scratch/M_Test")));
	TestFalse(TEXT("A third-party asset is not a project package"), IsProjectPackage(TEXT("/Game/_ThirdParty/Dragon/SK_Dragon")));
	TestTrue(TEXT("A third-party asset is a third-party package"), IsThirdPartyPackage(TEXT("/Game/_ThirdParty/Dragon/SK_Dragon")));
	TestFalse(TEXT("A folder that only starts like _ThirdParty is not third-party"), IsThirdPartyPackage(TEXT("/Game/_ThirdPartyKit/SM_Cube")));
	TestFalse(TEXT("A project asset is not a third-party package"), IsThirdPartyPackage(TEXT("/Game/_BossFight/Player/BP_Player")));

	TestTrue(TEXT("Fab is not tracked"), IsUntrackedFabPackage(TEXT("/Game/Fab/Dragon/SK_Dragon")));
	TestTrue(TEXT("_Fab is not tracked"), IsUntrackedFabPackage(TEXT("/Game/_Fab/Dragon/SK_Dragon")));
	TestFalse(TEXT("A folder that only starts like Fab is tracked"), IsUntrackedFabPackage(TEXT("/Game/Fabric/M_Cloth")));
	TestFalse(TEXT("_ThirdParty is tracked"), IsUntrackedFabPackage(TEXT("/Game/_ThirdParty/Dragon/SK_Dragon")));
	TestFalse(TEXT("The project folder is tracked"), IsUntrackedFabPackage(TEXT("/Game/_BossFight/Player/BP_Player")));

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

bool FBFAssetReferenceRulesTest::RunTest(const FString& Parameters)
{
	const TCHAR* const ProjectAsset = TEXT("/Game/_BossFight/Player/BP_Player");
	const TCHAR* const ThirdPartyAsset = TEXT("/Game/_ThirdParty/Dragon/SK_Dragon");
	const TCHAR* const MissingAsset = TEXT("/Game/_BossFight/Player/M_Missing");
	const auto FindErrors = [MissingAsset](const TCHAR* Package, const TCHAR* ReferencedPackage)
	{
		return BFAssetRules::CheckReferences(Package, { FName(ReferencedPackage) }, [MissingAsset](const FString& Existing)
		{
			return !Existing.Equals(MissingAsset) && !Existing.StartsWith(TEXT("/Game/Characters/"));
		});
	};
	const auto TestOnlyError = [this](const TCHAR* What, const TArray<FText>& Errors, const TCHAR* Label)
	{
		TestEqual(*FString::Printf(TEXT("%s: errors"), What), Errors.Num(), 1);
		TestTrue(*FString::Printf(TEXT("%s: the error is %s"), What, Label), Errors.Num() == 1 && Errors[0].ToString().StartsWith(Label));
	};

	TestOnlyError(TEXT("A project asset references _Fab"), FindErrors(ProjectAsset, TEXT("/Game/_Fab/Dragon/SK_Dragon")), TEXT("[Fab reference]"));
	TestOnlyError(TEXT("A project asset references Fab"), FindErrors(ProjectAsset, TEXT("/Game/Fab/Dragon/SK_Dragon")), TEXT("[Fab reference]"));
	TestEqual(TEXT("A project asset references _ThirdParty: errors"), FindErrors(ProjectAsset, ThirdPartyAsset).Num(), 0);
	TestOnlyError(TEXT("A third-party asset references _Fab"), FindErrors(ThirdPartyAsset, TEXT("/Game/_Fab/Dragon/T_Dragon")), TEXT("[Fab reference]"));
	TestOnlyError(TEXT("A third-party asset references Fab"), FindErrors(ThirdPartyAsset, TEXT("/Game/Fab/Dragon/T_Dragon")), TEXT("[Fab reference]"));
	TestEqual(TEXT("A third-party asset references _ThirdParty: errors"), FindErrors(ThirdPartyAsset, TEXT("/Game/_ThirdParty/Dragon/T_Dragon")).Num(), 0);

	TestOnlyError(TEXT("A project asset references Scratch"), FindErrors(ProjectAsset, TEXT("/Game/_BossFight/Scratch/M_Test")), TEXT("[Temporary reference]"));
	TestOnlyError(TEXT("A project asset references a missing asset"), FindErrors(ProjectAsset, MissingAsset), TEXT("[Broken reference]"));
	TestEqual(TEXT("A project asset references a C++ module: errors"), FindErrors(ProjectAsset, TEXT("/Script/Engine")).Num(), 0);
	TestEqual(TEXT("The skeleton references the missing source mesh: errors"),
		FindErrors(TEXT("/Game/_BossFight/Player/Mesh/SKEL_DarkKnight"), TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn")).Num(), 0);

	TestEqual(TEXT("A third-party asset references Scratch: errors"), FindErrors(ThirdPartyAsset, TEXT("/Game/_BossFight/Scratch/M_Test")).Num(), 0);
	TestEqual(TEXT("A third-party asset references a missing asset: errors"), FindErrors(ThirdPartyAsset, MissingAsset).Num(), 0);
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
	Registry.GetAssetsByPaths({ TEXT("/Game/_BossFight"), TEXT("/Game/_ThirdParty") }, Assets, true, true);
	int32 CheckedCount = 0;
	int32 ThirdPartyCount = 0;
	for (const FAssetData& Asset : Assets)
	{
		const FString PackageName = Asset.PackageName.ToString();
		if (!BFAssetRules::IsCheckedPackage(PackageName))
		{
			continue;
		}
		++CheckedCount;
		ThirdPartyCount += BFAssetRules::IsThirdPartyPackage(PackageName) ? 1 : 0;
		for (const FText& Error : BFAssetRules::CheckAsset(Registry, Asset))
		{
			AddError(FString::Printf(TEXT("%s: %s"), *Asset.PackageName.ToString(), *Error.ToString()));
		}
	}
	for (const FText& Error : BFAssetRules::FindUnusedExceptions(Registry))
	{
		AddError(Error.ToString());
	}
	TestTrue(TEXT("The registry lists project assets"), CheckedCount > ThirdPartyCount);
	TestTrue(TEXT("The registry lists third-party assets"), ThirdPartyCount > 0);
	AddInfo(FString::Printf(TEXT("Checked %d assets, %d of them third-party, in %.2f s"), CheckedCount, ThirdPartyCount, FPlatformTime::Seconds() - StartSeconds));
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
