#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/BFSwordTrailRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSwordTrailArcTest, "BossFight.Combat.SwordTrail.Rules.Arc",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSwordTrailLifetimeTest, "BossFight.Combat.SwordTrail.Rules.Lifetime",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace
{
	// A blade of length 100 turning about a fixed hilt, one sample per 1/30 s, DegreesPerSample apart.
	TArray<FBFSwordTrailSample> MakeSwing(int32 Count, float DegreesPerSample)
	{
		TArray<FBFSwordTrailSample> Samples;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Radians = FMath::DegreesToRadians(DegreesPerSample * Index);
			Samples.Add({FVector::ZeroVector, FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.f) * 100.f, Index / 30.0});
		}
		return Samples;
	}
}

bool FBFSwordTrailArcTest::RunTest(const FString& Parameters)
{
	const TArray<FBFSwordTrailSample> Samples = MakeSwing(4, 40.f);
	const double Now = Samples.Last().Time;
	const TArray<FBFSwordTrailPoint> Points = BFSwordTrailRules::BuildPoints(Samples, Now, 1.f, 5.f);

	// 3 gaps of 40 degrees in 5 degree steps, plus the newest edge.
	TestEqual(TEXT("Each 40 degree gap is split into 8 edges"), Points.Num(), 3 * 8 + 1);
	bool bOnArc = true;
	bool bStepsSmall = true;
	bool bOlderFirst = true;
	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		bOnArc &= FMath::IsNearlyEqual(static_cast<float>(Points[Index].Tip.Size()), 100.f, 0.01f);
		if (Index > 0)
		{
			const float Degrees = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Points[Index].Tip.GetSafeNormal(), Points[Index - 1].Tip.GetSafeNormal()), -1.f, 1.f)));
			bStepsSmall &= Degrees <= 7.5f;
			bOlderFirst &= Points[Index].Age > Points[Index - 1].Age;
		}
	}
	TestTrue(TEXT("Every tip stays at the blade length from the hilt, on the arc and not on a chord"), bOnArc);
	TestTrue(TEXT("Neighbouring edges are at most one and a half steps apart"), bStepsSmall);
	TestTrue(TEXT("Edges run from newest to oldest"), bOlderFirst);
	TestTrue(TEXT("The first edge is the newest sample"), Points[0].Tip.Equals(Samples.Last().Tip) && Points[0].Age == 0.f);
	TestTrue(TEXT("The last edge is the oldest sample"), Points.Last().Tip.Equals(Samples[0].Tip, 0.01f));
	return true;
}

bool FBFSwordTrailLifetimeTest::RunTest(const FString& Parameters)
{
	const TArray<FBFSwordTrailSample> Samples = MakeSwing(4, 10.f);
	const double Now = Samples.Last().Time;
	const float Lifetime = 1.5f / 30.f;
	const TArray<FBFSwordTrailPoint> Points = BFSwordTrailRules::BuildPoints(Samples, Now, Lifetime, 5.f);

	TestTrue(TEXT("The oldest edge is cut at the lifetime"), FMath::IsNearlyEqual(Points.Last().Age, Lifetime, 1e-4f));
	TestTrue(TEXT("The cut edge lies between the second and third newest samples"),
		Points.Last().Tip.Y < Samples[2].Tip.Y && Points.Last().Tip.Y > Samples[1].Tip.Y);

	TestEqual(TEXT("No samples, no edges"), BFSwordTrailRules::BuildPoints({}, 0.0, Lifetime, 5.f).Num(), 0);
	TestEqual(TEXT("Everything older than the lifetime leaves no edges"), BFSwordTrailRules::BuildPoints(Samples, Now + 1.0, Lifetime, 5.f).Num(), 0);
	return true;
}

#endif
