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

	TestTrue(TEXT("Holding the walk key walks at full stick tilt"), ShouldWalk(true, Forward, 0.7f));
	TestFalse(TEXT("Releasing the walk key at full stick tilt runs"), ShouldWalk(false, Forward, 0.7f));
	TestTrue(TEXT("Partial stick tilt walks without the walk key"), ShouldWalk(false, FVector2D(0.f, 0.4f), 0.7f));
	TestFalse(TEXT("Holding the walk key without movement input is not walking"), ShouldWalk(true, NoInput, 0.7f));

	TestTrue(TEXT("Ground speed above the threshold is moving"), IsMoving(20.f, 10.f));
	TestFalse(TEXT("Ground speed at the threshold is not moving"), IsMoving(10.f, 10.f));
	TestFalse(TEXT("Standing still is not moving"), IsMoving(0.f, 10.f));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLocomotionTransitionTest, "BossFight.MovementAndCamera.LocomotionTransitions",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLocomotionTransitionTest::RunTest(const FString& Parameters)
{
	using namespace BFPlayerMovementRules;

	FBFLocomotionTransitionInput Running;
	Running.bHasMoveIntent = true;
	Running.GroundSpeed = 430.f;
	Running.MoveSpeedThreshold = 1.f;
	Running.StopSpeedThreshold = 50.f;
	Running.bCanStop = true;

	const FBFLocomotionTransitions WhileRunning = SelectLocomotionTransitions(Running);
	TestTrue(TEXT("Move intent with speed enters Move"), WhileRunning.bShouldEnterMove);
	TestFalse(TEXT("Move intent does not enter Stop"), WhileRunning.bShouldEnterStop);
	TestFalse(TEXT("Move intent does not leave Move for Idle"), WhileRunning.bShouldEnterIdle);
	TestFalse(TEXT("Move intent does not leave Stop for Idle"), WhileRunning.bShouldLeaveStop);

	FBFLocomotionTransitionInput Released = Running;
	Released.bHasMoveIntent = false;
	const FBFLocomotionTransitions AfterRelease = SelectLocomotionTransitions(Released);
	TestTrue(TEXT("Releasing above the stop speed enters Stop"), AfterRelease.bShouldEnterStop);
	TestFalse(TEXT("Releasing above the stop speed does not go straight to Idle"), AfterRelease.bShouldEnterIdle);
	TestFalse(TEXT("Releasing does not enter Move"), AfterRelease.bShouldEnterMove);
	TestFalse(TEXT("Stop is kept until its clip finishes"), AfterRelease.bShouldLeaveStop);

	FBFLocomotionTransitionInput Slow = Released;
	Slow.GroundSpeed = 50.f;
	const FBFLocomotionTransitions AfterSlowRelease = SelectLocomotionTransitions(Slow);
	TestFalse(TEXT("Releasing at the stop speed does not enter Stop"), AfterSlowRelease.bShouldEnterStop);
	TestTrue(TEXT("Releasing at the stop speed goes to Idle"), AfterSlowRelease.bShouldEnterIdle);

	FBFLocomotionTransitionInput LockedOn = Released;
	LockedOn.bCanStop = false;
	const FBFLocomotionTransitions AfterLockedOnRelease = SelectLocomotionTransitions(LockedOn);
	TestFalse(TEXT("Releasing when stopping is not allowed does not enter Stop"), AfterLockedOnRelease.bShouldEnterStop);
	TestTrue(TEXT("Releasing when stopping is not allowed goes to Idle"), AfterLockedOnRelease.bShouldEnterIdle);
	TestTrue(TEXT("Stop is left for Idle when stopping is no longer allowed"), AfterLockedOnRelease.bShouldLeaveStop);

	FBFLocomotionTransitionInput Finished = Released;
	Finished.GroundSpeed = 0.f;
	Finished.bStopClipFinished = true;
	TestTrue(TEXT("A finished stop clip leaves Stop for Idle"), SelectLocomotionTransitions(Finished).bShouldLeaveStop);

	FBFLocomotionTransitionInput Restart = Released;
	Restart.bHasMoveIntent = true;
	Restart.GroundSpeed = 200.f;
	const FBFLocomotionTransitions AfterRestart = SelectLocomotionTransitions(Restart);
	TestTrue(TEXT("Pressing again during a stop enters Move"), AfterRestart.bShouldEnterMove);
	TestFalse(TEXT("Pressing again during a stop does not leave Stop for Idle"), AfterRestart.bShouldLeaveStop);

	FBFLocomotionTransitionInput Blocked = Running;
	Blocked.GroundSpeed = 0.f;
	const FBFLocomotionTransitions WhileBlocked = SelectLocomotionTransitions(Blocked);
	TestFalse(TEXT("Move intent without speed does not enter Move"), WhileBlocked.bShouldEnterMove);
	TestTrue(TEXT("Move intent without speed leaves Move for Idle"), WhileBlocked.bShouldEnterIdle);

	TestEqual(TEXT("Walk speed selects the walk gait"), SelectLocomotionGait(150.f, 150.f, 430.f, 650.f), EBFLocomotionGait::Walk);
	TestEqual(TEXT("Up to halfway to run speed is still walking"), SelectLocomotionGait(290.f, 150.f, 430.f, 650.f), EBFLocomotionGait::Walk);
	TestEqual(TEXT("Past halfway to run speed is running"), SelectLocomotionGait(291.f, 150.f, 430.f, 650.f), EBFLocomotionGait::Run);
	TestEqual(TEXT("A stick easing off from run speed is still running"), SelectLocomotionGait(400.f, 150.f, 430.f, 650.f), EBFLocomotionGait::Run);
	TestEqual(TEXT("Past halfway to sprint speed is sprinting"), SelectLocomotionGait(541.f, 150.f, 430.f, 650.f), EBFLocomotionGait::Sprint);

	TestTrue(TEXT("Releasing after moving by input in free movement uses stop braking"), ShouldUseStopBraking(false, true, false, false));
	TestFalse(TEXT("Holding movement input uses the general braking"), ShouldUseStopBraking(true, true, false, false));
	TestFalse(TEXT("Sliding after a dodge without movement input keeps the general braking"), ShouldUseStopBraking(false, false, false, false));
	TestFalse(TEXT("Lock-On keeps the general braking"), ShouldUseStopBraking(false, true, true, false));
	TestFalse(TEXT("Dodging uses the dodge braking"), ShouldUseStopBraking(false, true, false, true));

	const auto Point = [](float Speed, float Deceleration)
	{
		FBFStopBrakingPoint Result;
		Result.Speed = Speed;
		Result.Braking.Deceleration = Deceleration;
		return Result;
	};
	const FBFStopBrakingPoint Walk = Point(150.f, 375.f);
	const FBFStopBrakingPoint Run = Point(430.f, 1849.f);
	const FBFStopBrakingPoint Sprint = Point(650.f, 1056.f);
	TestEqual(TEXT("Below walk speed brakes like a walk"), InterpolateStopBraking(100.f, Walk, Run, Sprint).Deceleration, 375.f);
	TestEqual(TEXT("At run speed brakes like a run"), InterpolateStopBraking(430.f, Walk, Run, Sprint).Deceleration, 1849.f);
	TestEqual(TEXT("Halfway between walk and run speed blends the braking"), InterpolateStopBraking(290.f, Walk, Run, Sprint).Deceleration, 1112.f);
	TestEqual(TEXT("Halfway between run and sprint speed blends the braking"), InterpolateStopBraking(540.f, Walk, Run, Sprint).Deceleration, 1452.5f);
	TestEqual(TEXT("Above sprint speed brakes like a sprint"), InterpolateStopBraking(700.f, Walk, Run, Sprint).Deceleration, 1056.f);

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnFacingTest, "BossFight.MovementAndCamera.LockOnFacing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLockOnFacingTest::RunTest(const FString& Parameters)
{
	using namespace BFPlayerMovementRules;

	TestEqual(TEXT("The body turns toward the target by the turn rate"), StepLockOnFacingYaw(0.f, 90.f, 720.f, 0.05f), 36.f, 0.01f);
	TestEqual(TEXT("The body stops on the target"), StepLockOnFacingYaw(80.f, 90.f, 720.f, 0.05f), 90.f, 0.01f);
	TestEqual(TEXT("The body turns the short way across 180"), StepLockOnFacingYaw(170.f, -170.f, 720.f, 0.0125f), 179.f, 0.01f);
	TestEqual(TEXT("The body holds its yaw when the target is too close to have a direction"), StepLockOnFacingYaw(35.f, TOptional<float>(), 720.f, 0.05f), 35.f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMaxWalkSpeedTest, "BossFight.MovementAndCamera.MaxWalkSpeed",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFMaxWalkSpeedTest::RunTest(const FString& Parameters)
{
	using BFPlayerMovementRules::SelectMaxWalkSpeed;

	FBFMaxWalkSpeeds Speeds;
	Speeds.Walk = 150.f;
	Speeds.Run = 450.f;
	Speeds.Sprint = 700.f;
	Speeds.LockOnWalk = 140.f;
	Speeds.LockOnRun = 400.f;

	TestEqual(TEXT("Run by default"), SelectMaxWalkSpeed(false, false, false, false, Speeds), 450.f);
	TestEqual(TEXT("Walk input walks"), SelectMaxWalkSpeed(false, false, true, false, Speeds), 150.f);
	TestEqual(TEXT("Sprint"), SelectMaxWalkSpeed(true, false, false, false, Speeds), 700.f);
	TestEqual(TEXT("Lock-on run"), SelectMaxWalkSpeed(false, true, false, false, Speeds), 400.f);
	TestEqual(TEXT("Lock-on walk"), SelectMaxWalkSpeed(false, true, true, false, Speeds), 140.f);
	TestEqual(TEXT("A guard walks instead of running"), SelectMaxWalkSpeed(false, false, false, true, Speeds), 150.f);
	TestEqual(TEXT("A guard walks instead of sprinting"), SelectMaxWalkSpeed(true, false, false, true, Speeds), 150.f);
	TestEqual(TEXT("A guard under lock-on uses the lock-on walk"), SelectMaxWalkSpeed(false, true, false, true, Speeds), 140.f);
	TestEqual(TEXT("A guard with walk input still walks"), SelectMaxWalkSpeed(false, false, true, true, Speeds), 150.f);
	return true;
}

#endif
