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

	TestEqual(TEXT("Beyond the turn angle on the left turns left"), ChooseMove(-60.f, 3000.f, 985.f, 45.f, false), EBFBossMove::TurnLeft);
	TestEqual(TEXT("Beyond the turn angle on the right turns right"), ChooseMove(120.f, 500.f, 985.f, 45.f, false), EBFBossMove::TurnRight);
	TestEqual(TEXT("Within the turn angle and far walks"), ChooseMove(30.f, 3000.f, 985.f, 45.f, false), EBFBossMove::Walk);
	TestEqual(TEXT("Within the turn angle and near stops"), ChooseMove(30.f, 900.f, 985.f, 45.f, false), EBFBossMove::Stop);
	TestEqual(TEXT("Exactly at the turn angle turns"), ChooseMove(45.f, 3000.f, 985.f, 45.f, false), EBFBossMove::TurnRight);
	TestEqual(TEXT("Just under a 30-degree turn angle walks"), ChooseMove(29.9f, 3000.f, 985.f, 30.f, false), EBFBossMove::Walk);
	TestEqual(TEXT("Exactly at a 30-degree turn angle turns right"), ChooseMove(30.0f, 3000.f, 985.f, 30.f, false), EBFBossMove::TurnRight);
	TestEqual(TEXT("Exactly at a 30-degree turn angle on the left turns left"), ChooseMove(-30.0f, 3000.f, 985.f, 30.f, false), EBFBossMove::TurnLeft);
	TestFalse(TEXT("Just under the turn angle needs no turn"), ShouldTurn(-29.9f, 30.f));
	TestTrue(TEXT("Exactly at the turn angle needs a turn"), ShouldTurn(30.0f, 30.f));
	TestEqual(TEXT("A locked facing never turns or walks"), ChooseMove(170.f, 3000.f, 985.f, 45.f, true), EBFBossMove::Stop);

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
	return true;
}

#endif
