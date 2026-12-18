#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFBossAttackAbility.h"
#include "Animation/AnimMontage.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossAttackPhaseRules.h"

namespace BFBossAttackPhaseTestData
{
	// docs/game-rules.md "선딜레이 규칙": the tell and the attack together take at least 340 ms; the follow-through pose at least 170 ms.
	constexpr float MinWindup = 0.34f;
	constexpr float MinFollowThrough = 0.17f;
	const FName DragonDataPath = TEXT("/Game/_BossFight/Dragon/Data");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossAttackPhaseRulesTest, "BossFight.Dragon.Attack.PhaseRules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossAttackPhaseRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFBossAttackPhaseRules;
	using namespace BFBossAttackPhaseTestData;

	const FFloatInterval Windows[] = {FFloatInterval(2.67f, 2.87f), FFloatInterval(1.3f, 1.52f)};
	const FBFBossAttackPhases Phases = Measure(Windows, 3.1f, 1.f);
	TestTrue(TEXT("A montage with windows has an attack"), Phases.bHasAttack);
	TestEqual(TEXT("Windup runs to the earliest window"), Phases.Windup, 1.3f, 1.e-4f);
	TestEqual(TEXT("Follow-through runs from the latest window"), Phases.FollowThrough, 0.23f, 1.e-4f);
	TestTrue(TEXT("The combo meets the minimums"), MeetsMinimums(Phases, MinWindup, MinFollowThrough));

	const FFloatInterval Quick[] = {FFloatInterval(0.4f, 0.6f)};
	const FBFBossAttackPhases Fast = Measure(Quick, 0.9f, 1.25f);
	TestEqual(TEXT("A faster play rate shortens the windup"), Fast.Windup, 0.32f, 1.e-4f);
	TestFalse(TEXT("A windup under 340 ms fails"), MeetsMinimums(Fast, MinWindup, MinFollowThrough));

	const FBFBossAttackPhases Short = Measure(Quick, 0.7f, 1.f);
	TestFalse(TEXT("A follow-through under 170 ms fails"), MeetsMinimums(Short, MinWindup, MinFollowThrough));
	TestFalse(TEXT("A montage without windows has no attack"), Measure({}, 1.f, 1.f).bHasAttack);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossOptionalLinkTest, "BossFight.Dragon.Attack.OptionalLink",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossOptionalLinkTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("A roll under the chance takes the link"), UBFBossAttackAbility::TakesOptionalLink(0.5f, 0.49f));
	TestFalse(TEXT("A roll at the chance skips the link"), UBFBossAttackAbility::TakesOptionalLink(0.5f, 0.5f));
	TestFalse(TEXT("A chance of 0 never takes the link"), UBFBossAttackAbility::TakesOptionalLink(0.f, 0.f));
	TestTrue(TEXT("A chance of 1 takes the link"), UBFBossAttackAbility::TakesOptionalLink(1.f, 0.99f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossAttackWindupRuleTest, "BossFight.Dragon.Attack.WindupRule",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossAttackWindupRuleTest::RunTest(const FString& Parameters)
{
	using namespace BFBossAttackPhaseTestData;

	FARFilter Filter;
	Filter.PackagePaths.Add(DragonDataPath);
	Filter.ClassPaths.Add(UBFBossAttackDefinition::StaticClass()->GetClassPathName());
	TArray<FAssetData> Attacks;
	IAssetRegistry& AssetRegistry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	AssetRegistry.ScanPathsSynchronous({ DragonDataPath.ToString() });
	AssetRegistry.GetAssets(Filter, Attacks);
	TestTrue(TEXT("The dragon has attacks"), Attacks.Num() > 0);
	for (const FAssetData& AttackData : Attacks)
	{
		const UBFBossAttackDefinition* Attack = Cast<UBFBossAttackDefinition>(AttackData.GetAsset());
		const FString Name = AttackData.AssetName.ToString();
		if (!TestTrue(FString::Printf(TEXT("%s has a montage"), *Name), Attack && Attack->Montage))
		{
			continue;
		}
		TArray<FFloatInterval> Intervals;
		UBFBossAttackAbility::FindAttackIntervals(*Attack->Montage, Intervals);
		const float Rate = Attack->Montage->RateScale * Attack->PlayRate;
		const FBFBossAttackPhases Phases = BFBossAttackPhaseRules::Measure(Intervals, Attack->FollowThroughEnd, Rate);
		AddInfo(FString::Printf(TEXT("%s windup=%.3fs follow_through=%.3fs windows=%d"), *Name, Phases.Windup, Phases.FollowThrough, Intervals.Num()));
		TestTrue(FString::Printf(TEXT("%s has a hit window or a projectile window"), *Name), Phases.bHasAttack);
		// Facing locks ahead of the first interval of either kind, so a breath that hits only through projectiles locks too.
		TestTrue(FString::Printf(TEXT("%s locks facing at its first attack interval"), *Name),
			Intervals.Num() > 0 && FMath::IsNearlyEqual(UBFBossAttackAbility::FindFirstAttackStart(*Attack->Montage), Intervals[0].Min));
		TestTrue(FString::Printf(TEXT("%s windup %.3fs is at least %.2fs"), *Name, Phases.Windup, MinWindup), Phases.Windup >= MinWindup);
		TestTrue(FString::Printf(TEXT("%s follow-through %.3fs is at least %.2fs"), *Name, Phases.FollowThrough, MinFollowThrough), Phases.FollowThrough >= MinFollowThrough);
		TestTrue(FString::Printf(TEXT("%s follow-through ends inside the montage"), *Name), Attack->FollowThroughEnd <= Attack->Montage->GetPlayLength() + KINDA_SMALL_NUMBER);
	}
	return true;
}

#endif
