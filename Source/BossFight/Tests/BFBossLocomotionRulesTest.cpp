#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Boss/BFBossLocomotionRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossLocomotionRulesTest, "BossFight.Dragon.Locomotion.Rules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossLocomotionRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFBossLocomotionRules;

	TestEqual(TEXT("Target ahead is yaw 0"), SignedYawToTarget(FVector::ZeroVector, 0.f, FVector(100.f, 0.f, 0.f)), 0.f, 0.01f);
	TestEqual(TEXT("Target on the right is positive"), SignedYawToTarget(FVector::ZeroVector, 0.f, FVector(0.f, 100.f, 0.f)), 90.f, 0.01f);
	TestEqual(TEXT("Facing yaw 180 with a target at +Y is -90"), SignedYawToTarget(FVector::ZeroVector, 180.f, FVector(0.f, 100.f, 0.f)), -90.f, 0.01f);
	TestEqual(TEXT("Same spot is yaw 0"), SignedYawToTarget(FVector::ZeroVector, 30.f, FVector(0.f, 0.f, 50.f)), 0.f);

	TestFalse(TEXT("The turn keeps playing before the interruptible tail"), CanLeaveTurn(2.0f, 3.125f, 0.75f));
	TestTrue(TEXT("The turn can be left in the tail"), CanLeaveTurn(2.4f, 3.125f, 0.75f));

	TestEqual(TEXT("Facing locks 0.2 s before the hit window"), FacingLockTime(1.2f, 0.2f), 1.0f, 1.e-4f);
	TestEqual(TEXT("Facing lock never goes below zero"), FacingLockTime(0.1f, 0.2f), 0.f);
	TestFalse(TEXT("No lock before the lock position"), ShouldLockFacing(0.99f, 1.0f));
	TestTrue(TEXT("Lock at the lock position"), ShouldLockFacing(1.0f, 1.0f));
	{
		// A 0.05 s hitstop at montage 0.8 s (dilation 0.05) must not move the lock: world time runs on, the montage does not.
		float Position = 0.f;
		float WorldSeconds = 0.f;
		float HitStopEnd = -1.f;
		while (!ShouldLockFacing(Position, FacingLockTime(1.2f, 0.2f)))
		{
			if (Position >= 0.8f && HitStopEnd < 0.f)
			{
				HitStopEnd = WorldSeconds + 0.05f;
			}
			const bool bHitStop = WorldSeconds < HitStopEnd;
			Position += (1.f / 60.f) * (bHitStop ? 0.05f : 1.f);
			WorldSeconds += 1.f / 60.f;
		}
		TestTrue(TEXT("With a hitstop the lock still waits for montage 1.0 s"), Position >= 1.0f && Position < 1.0f + 1.f / 60.f + UE_KINDA_SMALL_NUMBER);
		TestTrue(TEXT("With a hitstop the lock comes later in world time"), WorldSeconds > 1.0f + 0.04f);
	}

	TestTrue(TEXT("Without a start time an attack tracks from its first frame"), ShouldTrack(0.f, 0.f));
	TestFalse(TEXT("Tracking waits for its start"), ShouldTrack(2.49f, 2.5f));
	TestTrue(TEXT("Tracking runs from its start on"), ShouldTrack(2.5f, 2.5f));

	TestEqual(TEXT("Far from the aim the turn keeps its rate"), SlowTowardAim(60.f, -90.f, 0.25f), 60.f);
	TestEqual(TEXT("Near the aim the turn slows down"), SlowTowardAim(60.f, -5.f, 0.25f), 20.f, 0.01f);
	TestEqual(TEXT("At the aim the turn is over"), SlowTowardAim(60.f, 0.f, 0.25f), 0.f);

	TestEqual(TEXT("The turn after the lock keeps its rate through the last hit window"), HitTurnRate(30.f, 2.87f, 2.87f, 3.1f), 30.f, 0.01f);
	TestTrue(TEXT("Then it slows down"), HitTurnRate(30.f, 3.f, 2.87f, 3.1f) > 1.f && HitTurnRate(30.f, 3.f, 2.87f, 3.1f) < 29.f);
	TestEqual(TEXT("It is over at its end"), HitTurnRate(30.f, 3.1f, 2.87f, 3.1f), 0.f, 0.01f);
	TestEqual(TEXT("Without an end it keeps its rate"), HitTurnRate(30.f, 4.f, 2.87f, 0.f), 30.f);

	const float Facing = AimedFacingYaw(FVector::ZeroVector, FVector(100.f, 0.f, 0.f), -27.5f);
	TestEqual(TEXT("An aim of -27.5 faces 27.5 to the right of the target"), Facing, 27.5f, 0.01f);
	TestEqual(TEXT("Facing that yaw puts the target at the aim angle"), SignedYawToTarget(FVector::ZeroVector, Facing, FVector(100.f, 0.f, 0.f)), -27.5f, 0.01f);
	TestEqual(TEXT("A zero aim faces the target"), AimedFacingYaw(FVector::ZeroVector, FVector(0.f, -100.f, 0.f), 0.f), -90.f, 0.01f);
	TestEqual(TEXT("The aimed yaw wraps"), AimedFacingYaw(FVector::ZeroVector, FVector(-100.f, 1.f, 0.f), -30.f), -150.57f, 0.05f);

	TestEqual(TEXT("A warped turn ends facing the target"), TurnWarpYaw(10.f, 60.f, 180.f), 70.f, 0.01f);
	TestEqual(TEXT("A warped left turn ends facing the target"), TurnWarpYaw(10.f, -135.f, 180.f), -125.f, 0.01f);
	TestEqual(TEXT("The warp stops at the maximum angle"), TurnWarpYaw(0.f, 170.f, 135.f), 135.f, 0.01f);
	TestEqual(TEXT("The warped yaw wraps"), TurnWarpYaw(170.f, 100.f, 180.f), -90.f, 0.01f);

	TestTrue(TEXT("A turn under the small turn angle uses the small clip"), UseSmallTurn(40.f, 60.f, true));
	TestTrue(TEXT("A left turn under the small turn angle uses the small clip"), UseSmallTurn(-40.f, 60.f, true));
	TestTrue(TEXT("Exactly at the small turn angle uses the small clip"), UseSmallTurn(-60.f, 60.f, true));
	TestFalse(TEXT("Beyond the small turn angle uses the 90-degree clip"), UseSmallTurn(60.5f, 60.f, true));
	TestFalse(TEXT("Beyond the small turn angle on the left uses the 90-degree clip"), UseSmallTurn(-120.f, 60.f, true));
	TestFalse(TEXT("Without a small clip every turn uses the 90-degree clip"), UseSmallTurn(30.f, 60.f, false));

	const FVector Place(1000.f, 1000.f, 300.f);
	TestEqual(TEXT("The way to a place is measured along the facing"), DistanceAhead(FVector(0.f, 1000.f, 0.f), 0.f, Place), 1000.f, 0.01f);
	TestEqual(TEXT("Beside the place no way is left"), DistanceAhead(FVector(1000.f, 700.f, 0.f), 0.f, Place), 0.f, 0.01f);
	TestEqual(TEXT("Past the place the way is negative"), DistanceAhead(FVector(1200.f, 1000.f, 0.f), 0.f, Place), -200.f, 0.01f);

	{
		constexpr float Radius = 500.f;
		constexpr float Second = 1.f;
		FVector StayPlace = FVector::ZeroVector;
		float Seconds = 0.f;
		for (const float X : { 100.f, -400.f, 450.f, 0.f })
		{
			Seconds = AdvanceStay(StayPlace, Seconds, FVector(X, 0.f, 0.f), Radius, Second);
		}
		TestEqual(TEXT("Steps around the place count as one stay"), Seconds, 4.f, 0.01f);
		Seconds = AdvanceStay(StayPlace, Seconds, FVector(100.f, 0.f, 2000.f), Radius, Second);
		TestEqual(TEXT("The height does not count"), Seconds, 5.f, 0.01f);
		Seconds = AdvanceStay(StayPlace, Seconds, FVector(0.f, 510.f, 0.f), Radius, Second);
		TestEqual(TEXT("Farther than the radius the stay starts again"), Seconds, 0.f);
		Seconds = AdvanceStay(StayPlace, Seconds, FVector(0.f, 900.f, 0.f), Radius, Second);
		TestEqual(TEXT("The new stay is around the new place"), Seconds, 1.f, 0.01f);
	}

	{
		constexpr float StepRise = 15.f;
		constexpr float ContactGap = 6.f;
		const auto CountLandings = [](bool bInTheAir, std::initializer_list<float> Rises)
		{
			int32 Landings = 0;
			for (const float Rise : Rises)
			{
				Landings += LandsPaw(bInTheAir, Rise, StepRise, ContactGap) ? 1 : 0;
			}
			return Landings;
		};
		TestEqual(TEXT("A paw in the air lands once, also when it sinks and comes back up"), CountLandings(true, { 60.f, 7.f, 6.f, -20.f, -50.f, 0.f }), 1);
		TestEqual(TEXT("A paw that rises from the floor lands too"), CountLandings(false, { 0.f, 16.f, 5.f }), 1);
		TestEqual(TEXT("A standing paw that only shifts does not land"), CountLandings(false, { 0.f, 14.f, 0.f, -50.f, 0.f }), 0);
		TestEqual(TEXT("A paw still in the air has not landed"), CountLandings(true, { 60.f, 20.f, 7.f }), 0);
	}
	TestTrue(TEXT("A step just ahead is due"), IsStepDue(0.8f, 0.875f, 2.25f, 0.1f));
	TestFalse(TEXT("A step farther ahead is not due"), IsStepDue(0.7f, 0.875f, 2.25f, 0.1f));
	TestFalse(TEXT("A step that has been played is not due"), IsStepDue(0.875f, 0.875f, 2.25f, 0.1f) || IsStepDue(0.9f, 0.875f, 2.25f, 0.1f));
	TestTrue(TEXT("A step at the start of the next round is due"), IsStepDue(2.2f, 0.02f, 2.25f, 0.1f));
	return true;
}

#endif
