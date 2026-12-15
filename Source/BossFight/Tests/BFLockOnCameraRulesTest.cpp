#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Camera/BFLockOnCameraRules.h"
#include "UObject/UObjectHash.h"
#include "UObject/UnrealType.h"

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

	double FractionAt(const FBFLockOnPitchQuery& Query, double Pitch)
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
	TestTrue(TEXT("The followed pitch shows too little of the player in this setup"), FractionAt(Floor, 24.0) < Floor.MinPlayerVisibleFraction);
	const double Solved = SolvePitch(Floor);
	TestTrue(TEXT("The chosen pitch is below the followed pitch"), Solved < 24.0);
	TestTrue(TEXT("The chosen pitch keeps the visible share at the floor"), FractionAt(Floor, Solved) >= Floor.MinPlayerVisibleFraction);
	TestTrue(TEXT("The chosen pitch is the largest that keeps the floor"), FractionAt(Floor, Solved + 0.01) < Floor.MinPlayerVisibleFraction);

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnRigValuesTest, "BossFight.MovementAndCamera.LockOnRigValues",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLockOnRigValuesTest::RunTest(const FString& Parameters)
{
	// Reads the rig through reflection so no file outside Camera/ includes Gameplay Cameras headers (AC6).
	const UObject* Rig = LoadObject<UObject>(nullptr, TEXT("/Game/_BossFight/Player/Camera/CR_LockOn.CR_LockOn"));
	const UClass* LimitClass = FindObject<UClass>(nullptr, TEXT("/Script/BossFight.BFLockOnLimitCameraNode"));
	if (!TestNotNull(TEXT("CR_LockOn loads"), Rig) || !TestNotNull(TEXT("The lock-on limit node class exists"), LimitClass))
	{
		return false;
	}
	TArray<UObject*> Inner;
	GetObjectsWithOuter(Rig, Inner);
	const UObject* Limit = nullptr;
	for (const UObject* Object : Inner)
	{
		if (Object->IsA(LimitClass))
		{
			TestNull(TEXT("CR_LockOn has one lock-on limit node"), Limit);
			Limit = Object;
		}
	}
	if (!TestNotNull(TEXT("CR_LockOn has a lock-on limit node"), Limit))
	{
		return false;
	}
	const auto Value = [&](const TCHAR* Name)
	{
		const FFloatProperty* Property = FindFProperty<FFloatProperty>(LimitClass, Name);
		TestNotNull(FString::Printf(TEXT("The limit node has %s"), Name), Property);
		return Property ? *Property->ContainerPtrToValuePtr<float>(Limit) : -1.f;
	};
	TestEqual(TEXT("Pitch follows 0.6 of the framing"), Value(TEXT("FollowFraction")), 0.6f);
	TestEqual(TEXT("Pitch stops at 45 degrees up"), Value(TEXT("MaxPitchDegrees")), 45.f);
	TestEqual(TEXT("65% of the player stays on screen"), Value(TEXT("MinPlayerVisibleFraction")), 0.65f);
	TestEqual(TEXT("Held yaw damping matches the T3 reframe damping"), Value(TEXT("YawDampingFactor")), 3.f);
	TestEqual(TEXT("Far held yaw damping is 15"), Value(TEXT("YawDampingFactorFar")), 15.f);
	TestEqual(TEXT("The yaw speed cap is 180 degrees per second"), Value(TEXT("MaxYawDegreesPerSecond")), 180.f);
	TestEqual(TEXT("The close yaw speed cap is off"), Value(TEXT("MaxYawDegreesPerSecondClose")), 0.f);
	TestEqual(TEXT("The yaw re-engage ramp is off"), Value(TEXT("YawReengageSeconds")), 0.f);
	return true;
}

#endif
