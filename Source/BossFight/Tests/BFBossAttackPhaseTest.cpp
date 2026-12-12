#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFBossAttackAbility.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossAttackPhaseRules.h"
#include "Boss/BFBossPatternSet.h"

namespace BFBossAttackPhaseTestData
{
	// Roadmap M2 "선딜레이 규칙": the tell and the attack together take at least 340 ms; the follow-through pose at least 170 ms.
	constexpr float MinWindup = 0.34f;
	constexpr float MinFollowThrough = 0.17f;
	const TCHAR* PhaseOnePatternsPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Patterns_Phase1.DA_Dragon_Patterns_Phase1");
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossAttackWindupRuleTest, "BossFight.Dragon.Attack.WindupRule",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossAttackWindupRuleTest::RunTest(const FString& Parameters)
{
	using namespace BFBossAttackPhaseTestData;

	const UBFBossPatternSet* Patterns = LoadObject<UBFBossPatternSet>(nullptr, PhaseOnePatternsPath);
	if (!TestNotNull(TEXT("Phase 1 pattern set loads"), Patterns))
	{
		return false;
	}
	TestTrue(TEXT("Phase 1 has patterns"), Patterns->Patterns.Num() > 0);
	for (const FBFBossPattern& Pattern : Patterns->Patterns)
	{
		const UBFBossAttackDefinition* Attack = Pattern.Attack;
		if (!TestTrue(FString::Printf(TEXT("%s has an attack with a montage"), *Pattern.Name.ToString()), Attack && Attack->Montage))
		{
			continue;
		}
		TArray<FFloatInterval> Intervals;
		UBFBossAttackAbility::FindAttackIntervals(*Attack->Montage, Intervals);
		const float Rate = Attack->Montage->RateScale * Attack->PlayRate;
		const FBFBossAttackPhases Phases = BFBossAttackPhaseRules::Measure(Intervals, Attack->FollowThroughEnd, Rate);
		AddInfo(FString::Printf(TEXT("%s windup=%.3fs follow_through=%.3fs windows=%d"), *Pattern.Name.ToString(), Phases.Windup, Phases.FollowThrough, Intervals.Num()));
		TestTrue(FString::Printf(TEXT("%s has a hit window or a projectile window"), *Pattern.Name.ToString()), Phases.bHasAttack);
		// Facing locks ahead of the first interval of either kind, so a breath that hits only through projectiles locks too.
		TestTrue(FString::Printf(TEXT("%s locks facing at its first attack interval"), *Pattern.Name.ToString()),
			Intervals.Num() > 0 && FMath::IsNearlyEqual(UBFBossAttackAbility::FindFirstAttackStart(*Attack->Montage), Intervals[0].Min));
		TestTrue(FString::Printf(TEXT("%s windup %.3fs is at least %.2fs"), *Pattern.Name.ToString(), Phases.Windup, MinWindup), Phases.Windup >= MinWindup);
		TestTrue(FString::Printf(TEXT("%s follow-through %.3fs is at least %.2fs"), *Pattern.Name.ToString(), Phases.FollowThrough, MinFollowThrough), Phases.FollowThrough >= MinFollowThrough);
		TestTrue(FString::Printf(TEXT("%s follow-through ends inside the montage"), *Pattern.Name.ToString()), Attack->FollowThroughEnd <= Attack->Montage->GetPlayLength() + KINDA_SMALL_NUMBER);
	}
	return true;
}

#endif
