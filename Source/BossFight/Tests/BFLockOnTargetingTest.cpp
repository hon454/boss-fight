#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Combat/BFLockOnTargeting.h"

namespace
{
	FBFLockOnQuery MakeQuery()
	{
		FBFLockOnQuery Query;
		Query.PlayerLocation = FVector::ZeroVector;
		Query.ViewLocation = FVector(-400.f, 0.f, 60.f);
		Query.ViewDirection = FVector::ForwardVector;
		Query.MaxDistance = 2000.f;
		Query.MaxViewAngleDegrees = 30.f;
		return Query;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnTargetSelectionTest, "BossFight.MovementAndCamera.LockOnTargetSelection",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLockOnTargetSelectionTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnTargeting;
	const FBFLockOnQuery Query = MakeQuery();

	TestEqual(TEXT("No points selects nothing"), SelectTarget(Query, {}), INDEX_NONE);

	const TArray<FVector> TooFar = { FVector(2500.f, 0.f, 60.f) };
	TestEqual(TEXT("A point beyond the distance limit is not selected"), SelectTarget(Query, TooFar), INDEX_NONE);

	const TArray<FVector> OutsideAngle = { FVector(0.f, 1000.f, 60.f), FVector(-800.f, 0.f, 60.f) };
	TestEqual(TEXT("Points outside the view angle are not selected"), SelectTarget(Query, OutsideAngle), INDEX_NONE);

	const TArray<FVector> Mixed = { FVector(2500.f, 0.f, 60.f), FVector(800.f, 300.f, 60.f), FVector(1500.f, 50.f, 60.f), FVector(0.f, 1000.f, 60.f) };
	TestEqual(TEXT("The point nearest the view direction wins among valid points"), SelectTarget(Query, Mixed), 2);

	const TArray<FVector> SameAngle = { FVector(1600.f, 0.f, 60.f), FVector(600.f, 0.f, 60.f) };
	TestEqual(TEXT("On an equal view angle the nearer point wins"), SelectTarget(Query, SameAngle), 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnReleaseAndTurnTest, "BossFight.MovementAndCamera.LockOnReleaseAndTurn",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLockOnReleaseAndTurnTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnTargeting;

	TestFalse(TEXT("Inside the break distance keeps the lock"), IsBeyondBreakDistance(FVector::ZeroVector, FVector(1000.f, 0.f, 0.f), 1500.f));
	TestTrue(TEXT("Past the break distance releases the lock"), IsBeyondBreakDistance(FVector::ZeroVector, FVector(1600.f, 0.f, 0.f), 1500.f));

	const float Turned = TurnYawToward(170.f, -170.f, 10.f, 0.01f);
	TestTrue(TEXT("The turn takes the short way across 180"), Turned > 170.f || Turned < -170.f);
	TestTrue(TEXT("A long frame does not overshoot the target yaw"), FMath::IsNearlyEqual(TurnYawToward(0.f, 90.f, 10.f, 5.f), 90.f, 0.01f));
	TestTrue(TEXT("A short frame turns part of the way"), TurnYawToward(0.f, 90.f, 10.f, 0.01f) > 0.f && TurnYawToward(0.f, 90.f, 10.f, 0.01f) < 90.f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnSwitchPointTest, "BossFight.MovementAndCamera.LockOnSwitchPoint",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLockOnSwitchPointTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnTargeting;

	FBFLockOnSwitchQuery Query;
	Query.PlayerLocation = FVector::ZeroVector;
	Query.ViewLocation = FVector(-400.f, 0.f, 0.f);
	Query.ViewRotation = FRotator::ZeroRotator;
	Query.MaxDistance = 2000.f;

	const TArray<FVector> Points = {
		FVector(1000.f, 0.f, 0.f),
		FVector(1000.f, -200.f, 0.f),
		FVector(1000.f, -500.f, 0.f),
		FVector(1000.f, 300.f, 0.f),
		FVector(2100.f, 150.f, 0.f),
		FVector(-800.f, 50.f, 0.f),
		FVector(1000.f, 0.f, 400.f)
	};

	TestEqual(TEXT("Right picks the nearest point to the right on screen"), SelectSwitchPoint(Query, Points, 0, EBFLockOnSwitchDirection::Right), 3);
	TestEqual(TEXT("Left picks the nearest point to the left on screen"), SelectSwitchPoint(Query, Points, 0, EBFLockOnSwitchDirection::Left), 1);
	TestEqual(TEXT("Left again goes one point further left"), SelectSwitchPoint(Query, Points, 1, EBFLockOnSwitchDirection::Left), 2);
	TestEqual(TEXT("No point further right keeps the current point"), SelectSwitchPoint(Query, Points, 3, EBFLockOnSwitchDirection::Right), INDEX_NONE);
	TestEqual(TEXT("No point further left keeps the current point"), SelectSwitchPoint(Query, Points, 2, EBFLockOnSwitchDirection::Left), INDEX_NONE);
	TestEqual(TEXT("No direction selects nothing"), SelectSwitchPoint(Query, Points, 0, EBFLockOnSwitchDirection::None), INDEX_NONE);

	const TArray<FVector> OnlyFar = { FVector(1000.f, 0.f, 0.f), FVector(2100.f, 150.f, 0.f) };
	TestEqual(TEXT("A point beyond the max distance is not a candidate"), SelectSwitchPoint(Query, OnlyFar, 0, EBFLockOnSwitchDirection::Right), INDEX_NONE);

	const TArray<FVector> OnlyBehind = { FVector(1000.f, 0.f, 0.f), FVector(-800.f, 50.f, 0.f) };
	TestEqual(TEXT("A point behind the view is not a candidate"), SelectSwitchPoint(Query, OnlyBehind, 0, EBFLockOnSwitchDirection::Right), INDEX_NONE);

	const TArray<FVector> Stacked = { FVector(1000.f, 0.f, 0.f), FVector(1000.f, 0.f, 400.f) };
	TestEqual(TEXT("A point straight above is neither left nor right"), SelectSwitchPoint(Query, Stacked, 0, EBFLockOnSwitchDirection::Right), INDEX_NONE);

	FBFLockOnSwitchQuery Turned = Query;
	Turned.ViewLocation = FVector(1000.f, -1400.f, 0.f);
	Turned.ViewRotation = FRotator(0.f, 90.f, 0.f);
	TestEqual(TEXT("Screen sides follow the view rotation"), SelectSwitchPoint(Turned, OnlyFar, 0, EBFLockOnSwitchDirection::Left), INDEX_NONE);
	const TArray<FVector> AlongX = { FVector(1000.f, 0.f, 0.f), FVector(1200.f, 0.f, 0.f), FVector(800.f, 0.f, 0.f) };
	TestEqual(TEXT("Facing +Y, a point at larger X is on the left"), SelectSwitchPoint(Turned, AlongX, 0, EBFLockOnSwitchDirection::Left), 1);
	TestEqual(TEXT("Facing +Y, a point at smaller X is on the right"), SelectSwitchPoint(Turned, AlongX, 0, EBFLockOnSwitchDirection::Right), 2);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnSwitchInputTest, "BossFight.MovementAndCamera.LockOnSwitchInput",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLockOnSwitchInputTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnTargeting;

	FBFLockOnSwitchInputSettings Settings;
	Settings.StickThreshold = 0.7f;
	Settings.StickRearmThreshold = 0.3f;
	Settings.MouseYawDegrees = 8.f;
	Settings.MouseWindowSeconds = 0.1f;
	Settings.IntervalSeconds = 0.3f;

	const auto Direction = [](const FBFLockOnSwitchInputResult& Result) { return static_cast<int32>(Result.Direction); };

	{
		FBFLockOnSwitchInputState State;
		TestEqual(TEXT("A light stick tilt does not switch"), Direction(EvaluateStickSwitchInput(State, Settings, 0.6f, 0.0)), 0);
		TestEqual(TEXT("A stick tilt past the threshold switches right"), Direction(EvaluateStickSwitchInput(State, Settings, 0.8f, 0.01)), 1);
		MarkSwitched(State, 0.01);

		int32 SwitchesWhileHeld = 0;
		for (double Time = 0.02; Time <= 1.01; Time += 1.0 / 60.0)
		{
			SwitchesWhileHeld += EvaluateStickSwitchInput(State, Settings, 0.8f, Time).Direction != EBFLockOnSwitchDirection::None ? 1 : 0;
		}
		TestEqual(TEXT("Holding the stick for a second switches only once"), SwitchesWhileHeld, 0);

		EvaluateStickSwitchInput(State, Settings, 0.4f, 1.02);
		TestEqual(TEXT("Easing to 0.4 does not re-arm the stick"), Direction(EvaluateStickSwitchInput(State, Settings, 0.8f, 1.03)), 0);
		EvaluateStickSwitchInput(State, Settings, 0.f, 1.04);
		TestEqual(TEXT("After returning to neutral the stick switches left"), Direction(EvaluateStickSwitchInput(State, Settings, -0.9f, 1.05)), -1);
		MarkSwitched(State, 1.05);

		EvaluateStickSwitchInput(State, Settings, 0.f, 1.15);
		const FBFLockOnSwitchInputResult Early = EvaluateStickSwitchInput(State, Settings, 0.9f, 1.25);
		TestEqual(TEXT("A second push within 0.3 s does not switch"), Direction(Early), 0);
		TestTrue(TEXT("A second push within 0.3 s is blocked by the interval"), Early.bBlockedByInterval);
		EvaluateStickSwitchInput(State, Settings, 0.f, 1.30);
		TestEqual(TEXT("A push after 0.3 s switches"), Direction(EvaluateStickSwitchInput(State, Settings, 0.9f, 1.36)), 1);
	}

	{
		FBFLockOnSwitchInputState State;
		TestEqual(TEXT("A small mouse move does not switch"), Direction(EvaluateMouseSwitchInput(State, Settings, 3.f, 0.0)), 0);
		TestEqual(TEXT("Mouse moves add up inside the window"), Direction(EvaluateMouseSwitchInput(State, Settings, 3.f, 0.05)), 0);
		TestEqual(TEXT("8 degrees within 0.1 s switches right"), Direction(EvaluateMouseSwitchInput(State, Settings, 3.f, 0.08)), 1);
		MarkSwitched(State, 0.08);

		const FBFLockOnSwitchInputResult Early = EvaluateMouseSwitchInput(State, Settings, -10.f, 0.2);
		TestTrue(TEXT("A mouse flick within 0.3 s is blocked"), Early.bBlockedByInterval && Early.Direction == EBFLockOnSwitchDirection::None);
		TestEqual(TEXT("A mouse flick after 0.3 s switches left"), Direction(EvaluateMouseSwitchInput(State, Settings, -10.f, 0.4)), -1);

		FBFLockOnSwitchInputState Slow;
		EvaluateMouseSwitchInput(Slow, Settings, 5.f, 0.0);
		TestEqual(TEXT("Moves older than 0.1 s drop out of the window"), Direction(EvaluateMouseSwitchInput(Slow, Settings, 5.f, 0.15)), 0);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnControlYawTest, "BossFight.MovementAndCamera.LockOnControlYaw",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLockOnControlYawTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnTargeting;

	FBFLockOnYawDeadZoneSettings DeadZone;
	DeadZone.CloseHalfWidth = 0.35f;
	DeadZone.FarHalfWidth = 0.02f;
	DeadZone.CloseDistance = 600.f;
	DeadZone.FarDistance = 1200.f;
	TestEqual(TEXT("Close points get the close half width"), GetYawDeadZoneHalfWidth(DeadZone, 100.f), 0.35f);
	TestEqual(TEXT("At the close distance the half width is the close value"), GetYawDeadZoneHalfWidth(DeadZone, 600.f), 0.35f);
	TestTrue(TEXT("Between the distances the half width is linear"), FMath::IsNearlyEqual(GetYawDeadZoneHalfWidth(DeadZone, 900.f), 0.185f, 1e-5f));
	TestEqual(TEXT("At the far distance the half width is the far value"), GetYawDeadZoneHalfWidth(DeadZone, 1200.f), 0.02f);
	TestEqual(TEXT("Far points get the far half width"), GetYawDeadZoneHalfWidth(DeadZone, 3000.f), 0.02f);

	TestTrue(TEXT("A point within the half width is inside"), IsInsideYawDeadZone(0.8, 0.5f, 0.35f));
	TestFalse(TEXT("A point past the half width is outside"), IsInsideYawDeadZone(0.9, 0.5f, 0.35f));

	FBFLockOnControlYawQuery Query;
	Query.CurrentYaw = 10.f;
	Query.FacingYaw = 90.f;
	Query.DeadZoneCenterX = 0.5f;
	Query.DeadZoneHalfWidth = 0.35f;
	Query.TurnSpeed = 1.f;
	Query.DeltaSeconds = 0.02f;

	Query.PointScreenX = 0.6;
	TestEqual(TEXT("A point inside the dead zone does not turn the control yaw"), StepControlYaw(Query), 10.f);

	Query.PointScreenX = 0.95;
	const float Turned = StepControlYaw(Query);
	TestTrue(TEXT("A point outside the dead zone turns the control yaw toward the facing"), Turned > 10.f && Turned < 90.f);
	TestTrue(TEXT("The turn uses the lock-on turn speed"), FMath::IsNearlyEqual(Turned, TurnYawToward(10.f, 90.f, 1.f, 0.02f), 1e-4f));

	Query.PointScreenX.Reset();
	TestTrue(TEXT("A point with no screen position turns the control yaw"), StepControlYaw(Query) > 10.f);

	Query.FacingYaw.Reset();
	Query.PointScreenX = 0.95;
	TestEqual(TEXT("A point inside the facing distance does not turn the control yaw"), StepControlYaw(Query), 10.f);
	return true;
}

#endif
