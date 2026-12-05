#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFGameplayTags.h"
#include "Character/BFPlayerMovementRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSprintRuleTest, "BossFight.MovementAndCamera.SprintRule",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFSprintRuleTest::RunTest(const FString& Parameters)
{
	using namespace BFPlayerMovementRules;

	const FVector2D NoInput = FVector2D::ZeroVector;
	const FVector2D Forward(0.f, 1.f);

	TestFalse(TEXT("No movement input means no sprint even on a long hold"), ShouldSprint(true, HasMoveInput(NoInput), false));
	TestTrue(TEXT("A long hold with movement input sprints"), ShouldSprint(true, HasMoveInput(Forward), false));
	TestFalse(TEXT("No long hold means no sprint"), ShouldSprint(false, HasMoveInput(Forward), false));
	TestFalse(TEXT("Exhaustion stops the sprint"), ShouldSprint(true, HasMoveInput(Forward), true));

	TestTrue(TEXT("Running out of Stamina while holding exhausts the sprint"), IsSprintExhausted(false, true, 0.f));
	TestTrue(TEXT("Exhaustion stays while the button is held even after Stamina regenerates"), IsSprintExhausted(true, true, 10.f));
	TestFalse(TEXT("Releasing the button clears exhaustion"), IsSprintExhausted(true, false, 0.f));
	TestFalse(TEXT("Holding with Stamina left is not exhausted"), IsSprintExhausted(false, true, 10.f));

	TestTrue(TEXT("Partial stick tilt under the threshold is walk input"), IsWalkInput(FVector2D(0.f, 0.4f), 0.7f));
	TestFalse(TEXT("Full stick tilt is not walk input"), IsWalkInput(Forward, 0.7f));
	TestFalse(TEXT("No input is not walk input"), IsWalkInput(NoInput, 0.7f));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDodgeSelectionTest, "BossFight.MovementAndCamera.DodgeSelection",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFDodgeSelectionTest::RunTest(const FString& Parameters)
{
	using namespace BFPlayerMovementRules;

	TestEqual(TEXT("Movement input selects Dodge Roll"), SelectDodgeInputTag(HasMoveInput(FVector2D(1.f, 0.f))), FGameplayTag(BFGameplayTags::InputTag_Dodge_DodgeRoll));
	TestEqual(TEXT("No movement input selects Backstep"), SelectDodgeInputTag(HasMoveInput(FVector2D::ZeroVector)), FGameplayTag(BFGameplayTags::InputTag_Dodge_Backstep));

	return true;
}

#endif
