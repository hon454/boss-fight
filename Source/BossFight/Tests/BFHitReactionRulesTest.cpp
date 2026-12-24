#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFGameplayTags.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFDamageRules.h"
#include "Combat/BFHitReactionRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitFromAngleTest, "BossFight.HitReaction.Rules.HitFromAngle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitDirectionTest, "BossFight.HitReaction.Rules.HitDirection",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHPChangeTest, "BossFight.HitReaction.Rules.HPChange",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitGradeRuleTest, "BossFight.HitReaction.Rules.HitGrade",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFHitReactionRulesTestData
{
	constexpr float FrontLimit = 45.f;
	constexpr float BackLimit = 135.f;
	constexpr float AngleTolerance = 0.01f;
}

bool FBFHitFromAngleTest::RunTest(const FString& Parameters)
{
	using namespace BFHitReactionRulesTestData;
	using BFHitReactionRules::GetHitFromAngle;

	TestEqual(TEXT("An attacker straight ahead is at 0"), GetHitFromAngle(FVector::ZeroVector, 0.f, FVector(200.f, 0.f, 0.f)), 0.f, AngleTolerance);
	TestEqual(TEXT("An attacker on the right (+Y) is at +90"), GetHitFromAngle(FVector::ZeroVector, 0.f, FVector(0.f, 200.f, 0.f)), 90.f, AngleTolerance);
	TestEqual(TEXT("An attacker on the left (-Y) is at -90"), GetHitFromAngle(FVector::ZeroVector, 0.f, FVector(0.f, -200.f, 0.f)), -90.f, AngleTolerance);
	TestEqual(TEXT("An attacker behind is at 180"), FMath::Abs(GetHitFromAngle(FVector::ZeroVector, 0.f, FVector(-200.f, 0.f, 0.f))), 180.f, AngleTolerance);
	TestEqual(TEXT("The victim's facing turns the angle"), GetHitFromAngle(FVector::ZeroVector, 90.f, FVector(0.f, 200.f, 0.f)), 0.f, AngleTolerance);
	TestEqual(TEXT("The angle wraps across 180"), GetHitFromAngle(FVector::ZeroVector, 170.f, FVector(-200.f, -50.f, 0.f)), 24.04f, 0.05f);
	TestEqual(TEXT("Height does not change the angle"), GetHitFromAngle(FVector::ZeroVector, 0.f, FVector(100.f, 100.f, 500.f)), 45.f, AngleTolerance);
	TestEqual(TEXT("An attacker on the victim is at 0"), GetHitFromAngle(FVector(10.f, 10.f, 0.f), 30.f, FVector(10.f, 10.f, 80.f)), 0.f, AngleTolerance);
	return true;
}

bool FBFHitDirectionTest::RunTest(const FString& Parameters)
{
	using namespace BFHitReactionRulesTestData;
	using BFHitReactionRules::SelectHitDirection;

	TestEqual(TEXT("0 is Front"), SelectHitDirection(0.f, FrontLimit, BackLimit), EBFHitDirection::Front);
	TestEqual(TEXT("The front limit is Front"), SelectHitDirection(45.f, FrontLimit, BackLimit), EBFHitDirection::Front);
	TestEqual(TEXT("-45 is Front"), SelectHitDirection(-45.f, FrontLimit, BackLimit), EBFHitDirection::Front);
	TestEqual(TEXT("Just past the front limit on the right is Right"), SelectHitDirection(45.1f, FrontLimit, BackLimit), EBFHitDirection::Right);
	TestEqual(TEXT("90 is Right"), SelectHitDirection(90.f, FrontLimit, BackLimit), EBFHitDirection::Right);
	TestEqual(TEXT("-90 is Left"), SelectHitDirection(-90.f, FrontLimit, BackLimit), EBFHitDirection::Left);
	TestEqual(TEXT("Just before the back limit on the left is Left"), SelectHitDirection(-134.9f, FrontLimit, BackLimit), EBFHitDirection::Left);
	TestEqual(TEXT("The back limit is Back"), SelectHitDirection(135.f, FrontLimit, BackLimit), EBFHitDirection::Back);
	TestEqual(TEXT("-135 is Back"), SelectHitDirection(-135.f, FrontLimit, BackLimit), EBFHitDirection::Back);
	TestEqual(TEXT("180 is Back"), SelectHitDirection(180.f, FrontLimit, BackLimit), EBFHitDirection::Back);
	TestEqual(TEXT("An unwound 270 is Left"), SelectHitDirection(270.f, FrontLimit, BackLimit), EBFHitDirection::Left);
	TestEqual(TEXT("Limits are data: 60 is Front with a 60 front limit"), SelectHitDirection(60.f, 60.f, 120.f), EBFHitDirection::Front);
	TestEqual(TEXT("Limits are data: 125 is Back with a 120 back limit"), SelectHitDirection(-125.f, 60.f, 120.f), EBFHitDirection::Back);
	return true;
}

bool FBFHPChangeTest::RunTest(const FString& Parameters)
{
	using namespace BFDamageRules;

	TestEqual(TEXT("A loss that leaves HP is Damaged"), ClassifyHPChange(100.f, 40.f), EBFHPChange::Damaged);
	TestEqual(TEXT("A loss to 0 is OutOfHP"), ClassifyHPChange(100.f, 0.f), EBFHPChange::OutOfHP);
	TestEqual(TEXT("A loss below 0 is OutOfHP"), ClassifyHPChange(10.f, -5.f), EBFHPChange::OutOfHP);
	TestEqual(TEXT("No change is None"), ClassifyHPChange(100.f, 100.f), EBFHPChange::None);
	TestEqual(TEXT("A heal is None"), ClassifyHPChange(40.f, 100.f), EBFHPChange::None);
	TestEqual(TEXT("A hit on 0 HP is None"), ClassifyHPChange(0.f, 0.f), EBFHPChange::None);
	TestEqual(TEXT("A guarded loss that leaves HP sends no damage"), ClassifyGuardedHPChange(100.f, 80.f), EBFHPChange::None);
	TestEqual(TEXT("A guarded loss to 0 is still OutOfHP"), ClassifyGuardedHPChange(15.f, 0.f), EBFHPChange::OutOfHP);
	TestEqual(TEXT("A guarded hit with no loss is None"), ClassifyGuardedHPChange(100.f, 100.f), EBFHPChange::None);
	return true;
}

bool FBFHitGradeRuleTest::RunTest(const FString& Parameters)
{
	using namespace BFHitReactionRulesTestData;
	using namespace BFHitReactionRules;

	TestFalse(TEXT("A faceplant does not turn the body before it falls"), SelectGradeReaction(EBFHitGrade::Faceplant, EBFHitDirection::Back).bTurnToAttacker);
	TestTrue(TEXT("No source object reads as stagger"), GetHitGrade(nullptr) == EBFHitGrade::Stagger);
	TestEqual(TEXT("An attacker on top keeps the current yaw"), GetYawToward(FVector::ZeroVector, FVector(0.f, 0.f, 200.f), 42.f), 42.f, AngleTolerance);
	return true;
}

#endif
