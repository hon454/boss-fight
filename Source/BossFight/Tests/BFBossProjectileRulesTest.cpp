#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Boss/BFBossProjectileRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossProjectileRulesTest, "BossFight.Dragon.Projectile.Rules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossProjectileRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFBossProjectileRules;

	TestEqual(TEXT("An emitter sends its first sphere when it opens"), CountEmissions(-1.f, 0.f, 0.1f), 1);
	TestEqual(TEXT("A single shot sends one sphere when it opens"), CountEmissions(-1.f, 0.f, 0.f), 1);
	TestEqual(TEXT("A single shot sends nothing after that"), CountEmissions(0.f, 2.f, 0.f), 0);
	int32 Total = CountEmissions(-1.f, 0.f, 0.1f);
	float Age = 0.f;
	for (int32 Tick = 0; Tick < 100; ++Tick)
	{
		const float Next = Age + 0.0317f;
		Total += CountEmissions(Age, Next, 0.1f);
		Age = Next;
	}
	TestEqual(TEXT("3.17 s at one sphere per 0.1 s sends 32 spheres whatever the frame length"), Total, 32);

	TestTrue(TEXT("A level flight keeps no vertical part"), LevelDirection(FVector(1.f, 0.f, -0.3f), true).Equals(FVector::ForwardVector, 1.e-4f));
	TestTrue(TEXT("A flight that is not level keeps its pitch"), LevelDirection(FVector(1.f, 0.f, -1.f), false).Z < -0.7f);
	constexpr float Speed = 2500.f;
	constexpr float Range = 2500.f;
	TestEqual(TEXT("The sphere is small at the mouth"), StraightRadius(50.f, 150.f, Range, 0.f), 50.f);
	TestEqual(TEXT("The sphere is full size at the end of the range"), StraightRadius(50.f, 150.f, Range, Range), 150.f);
	TestFalse(TEXT("The sphere is still flying before the end of the range"), IsStraightSpent(Speed, Range, 0.99f));
	TestTrue(TEXT("The sphere is gone at the end of the range"), IsStraightSpent(Speed, Range, 1.f));
	const FVector Start(0.f, 1200.f, 900.f);
	const FVector Landing(0.f, 250.f, 0.f);
	TestTrue(TEXT("A lob starts at the mouth"), LobPosition(Start, Landing, 300.f, 0.f).Equals(Start));
	TestTrue(TEXT("A lob ends on the landing point"), LobPosition(Start, Landing, 300.f, 1.f).Equals(Landing));
	TestEqual(TEXT("A lob rises ArcHeight above the line at its middle"), LobPosition(Start, Landing, 300.f, 0.5f).Z, 450.0 + 300.0, 1.e-3);

	const auto Between = [](const FVector& A, const FVector& B) { return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(A, B), -1.0, 1.0))); };
	constexpr double Tolerance = 1.e-2;
	const FVector Forward = FVector(1.f, 0.f, -1.f).GetSafeNormal();
	const FVector Inside = FVector(1.f, 0.2f, -0.9f);
	const FVector Outside = FVector(0.f, 1.f, 0.f);
	TestTrue(TEXT("A target inside the cone is aimed at directly"), AimDirection(Forward, Inside, 20.f).Equals(Inside.GetSafeNormal(), 1.e-4f));
	const FVector Clamped = AimDirection(Forward, Outside * 1500.f, 20.f);
	TestEqual(TEXT("A target outside the cone is aimed at the cone's edge"), Between(Clamped, Forward), 20.0, Tolerance);
	TestTrue(TEXT("The edge is a unit vector that leans toward the target"), Clamped.IsNormalized() && FVector::DotProduct(Clamped, Outside) > 0.3f);
	TestEqual(TEXT("A target behind still gets a direction on the cone's edge"), Between(AimDirection(Forward, -Forward, 20.f), Forward), 20.0, Tolerance);

	constexpr int32 Count = 7;
	constexpr double Degrees = 40.0;
	// Not square to the direction, as a bone's axis can be.
	const FVector Side = FVector(0.3, 1.0, 0.1);
	const auto Line = [&](int32 Index) { return FanDirection(Forward, Side, Degrees, Index, Count); };
	TestTrue(TEXT("The middle line of a fan keeps the direction"), Line(Count / 2).Equals(Forward, 1.e-6));
	for (int32 Index = 1; Index < Count; ++Index)
	{
		TestEqual(FString::Printf(TEXT("Lines %d and %d of a fan are one step apart"), Index - 1, Index), Between(Line(Index - 1), Line(Index)), Degrees / (Count - 1), Tolerance);
	}
	TestTrue(TEXT("The last line leaves on the side"), FVector::DotProduct(Line(Count - 1), Side) > FVector::DotProduct(Line(0), Side));
	return true;
}

#endif
