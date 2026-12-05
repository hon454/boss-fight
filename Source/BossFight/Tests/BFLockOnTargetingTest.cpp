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

#endif
