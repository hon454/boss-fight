#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Boss/BFBossLookAtRules.h"
#include "Boss/BFBossLookAtSettings.h"

namespace BFBossLookAtRulesTestData
{
	FBFBossLookAtLimits MakeLimits(EBFBossLookAtBeyondLimit BeyondLimit)
	{
		FBFBossLookAtLimits Limits;
		Limits.YawLimitDegrees = 60.f;
		Limits.PitchUpLimitDegrees = 20.f;
		Limits.PitchDownLimitDegrees = 40.f;
		Limits.BeyondLimit = BeyondLimit;
		return Limits;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossLookAtAnglesTest, "BossFight.Dragon.LookAt.Angles",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossLookAtAnglesTest::RunTest(const FString& Parameters)
{
	using namespace BFBossLookAtRules;
	using namespace BFBossLookAtRulesTestData;

	const FBFBossLookAtAngles Ahead = AnglesToTarget(FVector::ZeroVector, FVector(100.f, 0.f, 0.f));
	TestEqual(TEXT("Straight ahead is yaw 0"), Ahead.Yaw, 0.f);
	TestEqual(TEXT("Straight ahead is pitch 0"), Ahead.Pitch, 0.f);
	TestEqual(TEXT("Right side is yaw 90"), AnglesToTarget(FVector::ZeroVector, FVector(0.f, 100.f, 0.f)).Yaw, 90.f, 0.01f);
	TestEqual(TEXT("Below is negative pitch"), AnglesToTarget(FVector::ZeroVector, FVector(100.f, 0.f, -100.f)).Pitch, -45.f, 0.01f);
	TestEqual(TEXT("Behind left is yaw -150"), AnglesToTarget(FVector::ZeroVector, FVector(-FMath::Sqrt(3.f), -1.f, 0.f)).Yaw, -150.f, 0.01f);

	const FBFBossLookAtLimits Hold = MakeLimits(EBFBossLookAtBeyondLimit::HoldAtLimit);
	const FBFBossLookAtLimits Return = MakeLimits(EBFBossLookAtBeyondLimit::ReturnForward);
	const FBFBossLookAtAngles Inside{ 30.f, -10.f };
	TestEqual(TEXT("Inside the limits passes through"), DesiredAngles(Inside, Hold).Yaw, 30.f);
	TestEqual(TEXT("Pitch down clamps to the down limit"), DesiredAngles({ 0.f, -70.f }, Hold).Pitch, -40.f);
	TestEqual(TEXT("Pitch up clamps to the up limit"), DesiredAngles({ 0.f, 70.f }, Hold).Pitch, 20.f);
	TestEqual(TEXT("Hold keeps the yaw at the limit"), DesiredAngles({ -150.f, 0.f }, Hold).Yaw, -60.f);
	TestEqual(TEXT("Return goes back to forward yaw"), DesiredAngles({ -150.f, 10.f }, Return).Yaw, 0.f);
	TestEqual(TEXT("Return goes back to forward pitch"), DesiredAngles({ -150.f, 10.f }, Return).Pitch, 0.f);
	TestTrue(TEXT("Yaw past the limit is beyond"), IsBeyondYawLimit({ 61.f, 0.f }, Hold));
	TestFalse(TEXT("Yaw at the limit is not beyond"), IsBeyondYawLimit({ 60.f, 0.f }, Hold));

	const FVector Aim = AimPoint(FVector(10.f, 0.f, 0.f), { 90.f, 0.f }, 500.f);
	TestTrue(FString::Printf(TEXT("Aim point at yaw 90 lies on +Y (%s)"), *Aim.ToCompactString()), Aim.Equals(FVector(10.f, 500.f, 0.f), 0.01f));

	TestEqual(TEXT("A step moves speed times time"), StepToward({ 0.f, 0.f }, { 60.f, 0.f }, 90.f, 0.1f).Yaw, 9.f, 0.001f);
	TestEqual(TEXT("A step does not pass the target"), StepToward({ 55.f, 0.f }, { 60.f, 0.f }, 90.f, 0.1f).Yaw, 60.f);
	const FBFBossLookAtAngles Diagonal = StepToward({ 0.f, 0.f }, { 30.f, 40.f }, 100.f, 0.1f);
	TestTrue(FString::Printf(TEXT("Diagonal steps share one speed (%.3f, %.3f)"), Diagonal.Yaw, Diagonal.Pitch), FMath::IsNearlyEqual(Diagonal.Yaw, 6.f, 0.001f) && FMath::IsNearlyEqual(Diagonal.Pitch, 8.f, 0.001f));
	TestEqual(TEXT("Zero time does not move"), StepToward({ 1.f, 2.f }, { 30.f, 40.f }, 100.f, 0.f).Yaw, 1.f);
	TestEqual(TEXT("Rising uses the blend-in time"), BlendSeconds(0.2f, 1.f, 0.3f, 0.8f), 0.3f);
	TestEqual(TEXT("Falling uses the blend-out time"), BlendSeconds(0.8f, 0.f, 0.3f, 0.8f), 0.8f);
	TestEqual(TEXT("Falling with no blend-out uses the blend-in time"), BlendSeconds(0.8f, 0.f, 0.3f, 0.f), 0.3f);

	// The shares do not add up to one, as the asset's need not.
	const float Shares[] = { 1.f, 2.f, 3.f, 4.f };
	const TArray<float> Weights = SequentialWeights(Shares);
	if (TestEqual(TEXT("Every bone of the chain has a weight"), Weights.Num(), static_cast<int32>(UE_ARRAY_COUNT(Shares))))
	{
		float Remaining = 1.f;
		for (int32 Index = 0; Index < Weights.Num(); ++Index)
		{
			const float Part = Remaining * Weights[Index];
			TestEqual(FString::Printf(TEXT("Bone %d takes its share of the whole turn"), Index), Part, Shares[Index] / 10.f, 0.001f);
			Remaining -= Part;
		}
	}
	return true;
}

#endif
