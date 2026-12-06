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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnDodgeRollSelectionTest, "BossFight.MovementAndCamera.LockOnDodgeRollSelection",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLockOnDodgeRollSelectionTest::RunTest(const FString& Parameters)
{
	using namespace BFPlayerMovementRules;

	constexpr float ForwardLimit = 45.f;
	constexpr float SideLimit = 135.f;
	const auto Select = [](float Angle) { return SelectLockOnDodgeRollDirection(Angle, ForwardLimit, SideLimit); };

	TestEqual(TEXT("Toward the target rolls forward"), Select(0.f), EBFDodgeRollDirection::Forward);
	TestEqual(TEXT("Inside the right range rolls right"), Select(90.f), EBFDodgeRollDirection::Right);
	TestEqual(TEXT("Inside the left range rolls left"), Select(-90.f), EBFDodgeRollDirection::Left);
	TestEqual(TEXT("Inside the back right range rolls back right"), Select(160.f), EBFDodgeRollDirection::BackRight);
	TestEqual(TEXT("Inside the back left range rolls back left"), Select(-160.f), EBFDodgeRollDirection::BackLeft);

	TestEqual(TEXT("45 degrees belongs to forward"), Select(45.f), EBFDodgeRollDirection::Forward);
	TestEqual(TEXT("-45 degrees belongs to forward"), Select(-45.f), EBFDodgeRollDirection::Forward);
	TestEqual(TEXT("135 degrees belongs to right"), Select(135.f), EBFDodgeRollDirection::Right);
	TestEqual(TEXT("-135 degrees belongs to left"), Select(-135.f), EBFDodgeRollDirection::Left);
	TestEqual(TEXT("Just past 45 degrees rolls right"), Select(45.1f), EBFDodgeRollDirection::Right);
	TestEqual(TEXT("Just past 135 degrees rolls back right"), Select(135.1f), EBFDodgeRollDirection::BackRight);
	TestEqual(TEXT("Just past -135 degrees rolls back left"), Select(-135.1f), EBFDodgeRollDirection::BackLeft);

	TestEqual(TEXT("Exactly behind at 180 degrees rolls back right"), Select(180.f), EBFDodgeRollDirection::BackRight);
	TestEqual(TEXT("Exactly behind at -180 degrees rolls back right"), Select(-180.f), EBFDodgeRollDirection::BackRight);
	TestEqual(TEXT("Angles outside one turn are unwound"), Select(270.f), EBFDodgeRollDirection::Left);

	TestEqual(TEXT("A forward roll faces the input"), GetLockOnDodgeRollFacingYaw(30.f, EBFDodgeRollDirection::Forward), 30.f);
	TestEqual(TEXT("A right roll faces 90 degrees left of the input"), GetLockOnDodgeRollFacingYaw(60.f, EBFDodgeRollDirection::Right), -30.f);
	TestEqual(TEXT("A left roll faces 90 degrees right of the input"), GetLockOnDodgeRollFacingYaw(-100.f, EBFDodgeRollDirection::Left), -10.f);
	TestEqual(TEXT("A back roll faces away from the input"), GetLockOnDodgeRollFacingYaw(150.f, EBFDodgeRollDirection::BackRight), -30.f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnStrafeClipTest, "BossFight.MovementAndCamera.LockOnStrafeClip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLockOnStrafeClipTest::RunTest(const FString& Parameters)
{
	using namespace BFPlayerMovementRules;

	constexpr float SideClipAngle = 60.f;
	constexpr float BackClipAngle = 120.f;
	const auto Select = [](float Direction, float Current, float Hysteresis)
	{
		return SelectLockOnStrafeClipDirection(Direction, Current, SideClipAngle, BackClipAngle, Hysteresis);
	};

	TestEqual(TEXT("Moving toward the target plays the forward clip"), Select(0.f, 0.f, 0.f), 0.f);
	TestEqual(TEXT("Moving right plays the right clip"), Select(90.f, 0.f, 0.f), 90.f);
	TestEqual(TEXT("Moving left plays the left clip"), Select(-90.f, 0.f, 0.f), -90.f);
	TestEqual(TEXT("Moving away plays the back clip"), Select(180.f, 0.f, 0.f), 180.f);
	TestEqual(TEXT("Moving away at -180 plays the back clip"), Select(-180.f, 0.f, 0.f), 180.f);

	TestEqual(TEXT("Front diagonal plays the forward clip"), Select(45.f, 0.f, 0.f), 0.f);
	TestEqual(TEXT("Front left diagonal plays the forward clip"), Select(-45.f, 0.f, 0.f), 0.f);
	TestEqual(TEXT("Back diagonal plays the back clip"), Select(135.f, 0.f, 0.f), 180.f);
	TestEqual(TEXT("Back left diagonal plays the back clip"), Select(-135.f, 0.f, 0.f), 180.f);

	TestEqual(TEXT("The side clip angle belongs to the side clip"), Select(60.f, 0.f, 0.f), 90.f);
	TestEqual(TEXT("The back clip angle belongs to the back clip"), Select(-120.f, 0.f, 0.f), 180.f);
	TestEqual(TEXT("Angles outside one turn are unwound"), Select(270.f, 0.f, 0.f), -90.f);

	TestEqual(TEXT("The forward clip holds past the side angle inside the hysteresis"), Select(65.f, 0.f, 10.f), 0.f);
	TestEqual(TEXT("The forward clip changes past the hysteresis"), Select(71.f, 0.f, 10.f), 90.f);
	TestEqual(TEXT("The side clip holds below the side angle inside the hysteresis"), Select(55.f, 90.f, 10.f), 90.f);
	TestEqual(TEXT("The side clip changes to forward past the hysteresis"), Select(49.f, 90.f, 10.f), 0.f);
	TestEqual(TEXT("The side clip holds past the back angle inside the hysteresis"), Select(-125.f, -90.f, 10.f), -90.f);
	TestEqual(TEXT("The back clip holds below the back angle inside the hysteresis"), Select(115.f, 180.f, 10.f), 180.f);
	TestEqual(TEXT("The back clip changes to the side past the hysteresis"), Select(109.f, 180.f, 10.f), 90.f);

	TestEqual(TEXT("The forward clip warps by the move direction"), GetOrientationWarpAngle(45.f, 0.f), 45.f);
	TestEqual(TEXT("The right clip warps back toward forward"), GetOrientationWarpAngle(60.f, 90.f), -30.f);
	TestEqual(TEXT("The back clip warps the short way on the right"), GetOrientationWarpAngle(135.f, 180.f), -45.f);
	TestEqual(TEXT("The back clip warps the short way on the left"), GetOrientationWarpAngle(-135.f, 180.f), 45.f);
	TestEqual(TEXT("No movement means no warp"), GetOrientationWarpAngle(0.f, 0.f), 0.f);

	return true;
}

#endif
