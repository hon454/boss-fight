#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Camera/BFLockOnCameraRules.h"

namespace BFLockOnCameraRulesTestData
{
	FBFLockOnPitchQuery MakeFloorQuery()
	{
		FBFLockOnPitchQuery Query;
		Query.ControlPitch = 0.0;
		Query.FramedPitch = 40.0;
		Query.FollowFraction = 0.6;
		Query.MinPitch = -60.0;
		Query.MaxPitch = 45.0;
		Query.MinPlayerVisibleFraction = 0.65;
		Query.CameraLocation = FVector::ZeroVector;
		Query.VerticalHalfTan = 0.5;
		Query.CapsuleBottom = FVector(300.0, 0.0, -200.0);
		Query.CapsuleTop = FVector(300.0, 0.0, -20.0);
		return Query;
	}

	double VisibleShareAt(const FBFLockOnPitchQuery& Query, double Pitch)
	{
		return BFLockOnCameraRules::GetVisibleFraction(Query.CameraLocation, FRotator(Pitch, Query.Yaw, 0.0), Query.VerticalHalfTan, Query.CapsuleBottom, Query.CapsuleTop);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnVisibleFractionTest, "BossFight.MovementAndCamera.LockOnVisibleFraction",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLockOnVisibleFractionTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnCameraRules;
	const FRotator Level = FRotator::ZeroRotator;

	TestTrue(TEXT("A capsule inside the vertical view is fully visible"),
		FMath::IsNearlyEqual(GetVisibleFraction(FVector::ZeroVector, Level, 0.5, FVector(400.0, 0.0, -100.0), FVector(400.0, 0.0, 100.0)), 1.0, 1e-6));
	TestTrue(TEXT("A capsule crossing the top edge counts the part below the edge"),
		FMath::IsNearlyEqual(GetVisibleFraction(FVector::ZeroVector, Level, 0.5, FVector(400.0, 0.0, 100.0), FVector(400.0, 0.0, 300.0)), 0.5, 1e-6));
	TestTrue(TEXT("A capsule crossing the bottom edge counts the part above the edge"),
		FMath::IsNearlyEqual(GetVisibleFraction(FVector::ZeroVector, Level, 0.5, FVector(400.0, 0.0, -300.0), FVector(400.0, 0.0, -100.0)), 0.5, 1e-6));
	TestEqual(TEXT("A capsule behind the camera is not visible"), GetVisibleFraction(FVector::ZeroVector, Level, 0.5, FVector(-400.0, 0.0, -100.0), FVector(-400.0, 0.0, 100.0)), 0.0);
	TestEqual(TEXT("A capsule entirely above the view is not visible"), GetVisibleFraction(FVector::ZeroVector, Level, 0.5, FVector(400.0, 0.0, 300.0), FVector(400.0, 0.0, 500.0)), 0.0);
	TestTrue(TEXT("Looking up moves the visible band up"),
		GetVisibleFraction(FVector::ZeroVector, FRotator(30.0, 0.0, 0.0), 0.5, FVector(400.0, 0.0, -300.0), FVector(400.0, 0.0, -100.0)) < 0.5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnPitchLimitTest, "BossFight.MovementAndCamera.LockOnPitchLimit",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLockOnPitchLimitTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnCameraRules;
	using namespace BFLockOnCameraRulesTestData;

	FBFLockOnPitchQuery Free = MakeFloorQuery();
	Free.MinPlayerVisibleFraction = 0.0;
	TestTrue(TEXT("The pitch follows a share of the framing's change"), FMath::IsNearlyEqual(SolvePitch(Free), 24.0, 1e-6));
	Free.FramedPitch = 100.0;
	TestTrue(TEXT("The pitch stops at the upper limit"), FMath::IsNearlyEqual(SolvePitch(Free), 45.0, 1e-6));
	Free.FramedPitch = -150.0;
	TestTrue(TEXT("The pitch stops at the lower limit"), FMath::IsNearlyEqual(SolvePitch(Free), -60.0, 1e-6));

	const FBFLockOnPitchQuery Floor = MakeFloorQuery();
	TestTrue(TEXT("The followed pitch shows too little of the player in this setup"), VisibleShareAt(Floor, 24.0) < Floor.MinPlayerVisibleFraction);
	const double Solved = SolvePitch(Floor);
	TestTrue(TEXT("The chosen pitch is below the followed pitch"), Solved < 24.0);
	TestTrue(TEXT("The chosen pitch keeps the visible share at the floor"), VisibleShareAt(Floor, Solved) >= Floor.MinPlayerVisibleFraction);
	TestTrue(TEXT("The chosen pitch is the largest that keeps the floor"), VisibleShareAt(Floor, Solved + 0.01) < Floor.MinPlayerVisibleFraction);

	FBFLockOnPitchQuery Enough = MakeFloorQuery();
	Enough.FramedPitch = -20.0;
	TestTrue(TEXT("A pitch that already keeps the floor is not lowered"), FMath::IsNearlyEqual(SolvePitch(Enough), -12.0, 1e-6));

	FBFLockOnPitchQuery Unreachable = MakeFloorQuery();
	Unreachable.CapsuleBottom = FVector(-300.0, 0.0, -200.0);
	Unreachable.CapsuleTop = FVector(-300.0, 0.0, -20.0);
	const double Fallback = SolvePitch(Unreachable);
	TestTrue(TEXT("When no pitch keeps the floor the result stays within the limits"), Fallback >= Unreachable.MinPitch && Fallback <= 24.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnPitchWhilePlayerIsOffViewTest, "BossFight.MovementAndCamera.LockOnPitchStaysSmoothWithPlayerOffView",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLockOnPitchWhilePlayerIsOffViewTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnCameraRules;
	using namespace BFLockOnCameraRulesTestData;

	FBFLockOnPitchQuery Query = MakeFloorQuery();
	Query.HorizontalHalfTan = 0.6;
	const double YawStep = 3.0;
	double Previous = SolvePitch(Query);
	double LargestStep = 0.0;
	for (double Yaw = YawStep; Yaw <= 360.0; Yaw += YawStep)
	{
		Query.Yaw = Yaw;
		const double Pitch = SolvePitch(Query);
		LargestStep = FMath::Max(LargestStep, FMath::Abs(Pitch - Previous));
		Previous = Pitch;
	}
	TestTrue(FString::Printf(TEXT("A full turn of the view past the player never pitches faster than it turns (largest step %.2f)"), LargestStep), LargestStep < YawStep);

	const double InView = 0.9 * FMath::RadiansToDegrees(FMath::Atan(Query.HorizontalHalfTan));
	const FVector Player = 0.5 * (Query.CapsuleBottom + Query.CapsuleTop);
	TestTrue(TEXT("With the player in view the check uses the view's own yaw"), FMath::IsNearlyEqual(GetPlayerCheckYaw(Query.CameraLocation, InView, Query.HorizontalHalfTan, Player), InView, 1e-6));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnReleaseKeepsViewTest, "BossFight.MovementAndCamera.LockOnReleaseKeepsView",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLockOnReleaseKeepsViewTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnCameraRules;
	using namespace BFLockOnCameraRulesTestData;

	FBFLockOnPitchQuery Framed = MakeFloorQuery();
	Framed.Yaw = 95.0;
	const FRotator Held(-7.0, 5.0, 0.0);
	TestTrue(TEXT("A release leaves the view where it was held"), GetRotationWithoutPoint(Held, Framed).Equals(Held, 1e-6));
	TestTrue(TEXT("A rig that never held a view uses the framing"), GetRotationWithoutPoint({}, Framed).Equals(FRotator(SolvePitch(Framed), Framed.Yaw, 0.0), 1e-6));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnRaisedPointTest, "BossFight.MovementAndCamera.LockOnRaisedPoint",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLockOnRaisedPointTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnCameraRules;

	TestEqual(TEXT("Without a height range no point is raised"), GetRaisedAlpha(5000.0, 0.0, 0.0), 0.0);
	TestEqual(TEXT("A point below the range is not raised"), GetRaisedAlpha(600.0, 700.0, 900.0), 0.0);
	TestEqual(TEXT("A point above the range is raised in full"), GetRaisedAlpha(1000.0, 700.0, 900.0), 1.0);
	TestTrue(TEXT("Without damping the change is at once"), FMath::IsNearlyEqual(StepRaisedAlpha(0.0, 1.0, 0.0, 0.02), 1.0));
	TestTrue(TEXT("Two half steps of the damping are one whole step"),
		FMath::IsNearlyEqual(StepRaisedAlpha(StepRaisedAlpha(0.2, 1.0, 5.0, 0.01), 1.0, 5.0, 0.01), StepRaisedAlpha(0.2, 1.0, 5.0, 0.02), 1e-9));

	const FVector Centre(100.0, 200.0, 90.0);
	const FVector Camera = Centre + FRotator(20.0, 30.0, 0.0).Vector() * 480.0;
	const auto ElevationOf = [&Centre](const FVector& Location) { return (Location - Centre).Rotation().Pitch; };
	const FVector Lowered = LowerCamera(Centre, Camera, 5.0, 1.0);
	TestTrue(TEXT("The lowered camera stands at the highest angle allowed"), FMath::IsNearlyEqual(ElevationOf(Lowered), 5.0, 1e-6));
	TestTrue(TEXT("The lowered camera keeps its distance"), FMath::IsNearlyEqual((Lowered - Centre).Size(), 480.0, 1e-6));
	TestTrue(TEXT("The lowered camera keeps its side"), FMath::IsNearlyEqual((Lowered - Centre).Rotation().Yaw, 30.0, 1e-6));
	TestTrue(TEXT("Half the share lowers it half the way"), FMath::IsNearlyEqual(ElevationOf(LowerCamera(Centre, Camera, 5.0, 0.5)), 12.5, 1e-6));
	TestTrue(TEXT("Without a share the camera keeps its place"), LowerCamera(Centre, Camera, 5.0, 0.0).Equals(Camera, 1e-6));
	const FVector Low = Centre + FRotator(-10.0, 30.0, 0.0).Vector() * 480.0;
	TestTrue(TEXT("A camera that is already lower is not lifted"), LowerCamera(Centre, Low, 5.0, 1.0).Equals(Low, 1e-6));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnHeldYawTest, "BossFight.MovementAndCamera.LockOnHeldYaw",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLockOnHeldYawTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnCameraRules;

	TestTrue(TEXT("A point straight ahead is at the screen centre"), FMath::IsNearlyEqual(GetScreenX(FVector::ZeroVector, FRotator::ZeroRotator, 1.0, FVector(500.0, 0.0, 0.0)).Get(-1.0), 0.5, 1e-6));
	TestTrue(TEXT("A point 45 degrees right is at the right edge of a 90 degree view"),
		FMath::IsNearlyEqual(GetScreenX(FVector::ZeroVector, FRotator::ZeroRotator, 1.0, FVector(500.0, 500.0, 0.0)).Get(-1.0), 1.0, 1e-6));
	TestFalse(TEXT("A point behind the camera has no screen position"), GetScreenX(FVector::ZeroVector, FRotator::ZeroRotator, 1.0, FVector(-500.0, 0.0, 0.0)).IsSet());

	FBFLockOnYawStepQuery Query;
	Query.HeldYaw = 0.0;
	Query.FramedYaw = 90.0;
	Query.DampingFactor = 3.0;
	Query.DeltaSeconds = 0.02;
	const double Partial = StepHeldYaw(Query);
	TestTrue(TEXT("The held yaw moves part of the way toward the framing yaw"), Partial > 0.0 && Partial < 90.0);
	TestTrue(TEXT("The step is the damped share of the gap"), FMath::IsNearlyEqual(Partial, 90.0 * (1.0 - FMath::Exp(-0.06)), 1e-6));

	Query.MaxDegreesPerSecond = 10.0;
	TestTrue(TEXT("The speed cap limits the step"), FMath::IsNearlyEqual(StepHeldYaw(Query), 0.2, 1e-6));
	Query.MaxDegreesPerSecond = 0.0;

	Query.Engagement = 0.0;
	TestTrue(TEXT("No engagement keeps the held yaw"), FMath::IsNearlyEqual(StepHeldYaw(Query), 0.0, 1e-9));
	Query.Engagement = 1.0;

	Query.HeldYaw = 170.0;
	Query.FramedYaw = -170.0;
	const double Across = StepHeldYaw(Query);
	TestTrue(TEXT("The held yaw takes the short way across 180"), Across > 170.0 || Across < -170.0);

	Query.HeldYaw = 0.0;
	Query.FramedYaw = 0.0;
	Query.Engagement = 0.0;
	Query.LeadDegreesPerSecond = 50.0;
	TestTrue(TEXT("The lead turns the held yaw without engagement"), FMath::IsNearlyEqual(StepHeldYaw(Query), 1.0, 1e-9));
	Query.MaxDegreesPerSecond = 20.0;
	TestTrue(TEXT("The speed cap also limits the lead"), FMath::IsNearlyEqual(StepHeldYaw(Query), 0.4, 1e-9));
	Query.MaxDegreesPerSecond = 0.0;
	Query.LeadDegreesPerSecond = 0.0;
	Query.Engagement = 1.0;

	TestTrue(TEXT("Without a close cap the far cap applies"), FMath::IsNearlyEqual(GetYawRateCap(0.0, 720.0, 0.0), 720.0));
	TestTrue(TEXT("Between both caps the cap is linear"), FMath::IsNearlyEqual(GetYawRateCap(120.0, 720.0, 0.5), 420.0));
	TestTrue(TEXT("Without a far cap the close cap rises"), FMath::IsNearlyEqual(GetYawRateCap(120.0, 0.0, 0.5), 240.0));
	TestTrue(TEXT("Without a far cap there is no cap far away"), FMath::IsNearlyEqual(GetYawRateCap(120.0, 0.0, 1.0), 0.0));

	TestTrue(TEXT("Without a re-engage time the damping is full at once"), FMath::IsNearlyEqual(GetEngagement(0.0, 0.0), 1.0));
	TestTrue(TEXT("The re-engage ramp is linear"), FMath::IsNearlyEqual(GetEngagement(0.25, 0.5), 0.5));
	TestTrue(TEXT("The re-engage ramp ends at full damping"), FMath::IsNearlyEqual(GetEngagement(2.0, 0.5), 1.0));
	return true;
}

#endif
