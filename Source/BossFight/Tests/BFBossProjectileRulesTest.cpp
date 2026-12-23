#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Boss/BFBossProjectileRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossProjectileIntervalTest, "BossFight.Dragon.Projectile.MinHitInterval",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossProjectileIntervalTest::RunTest(const FString& Parameters)
{
	using namespace BFBossProjectileRules;

	TestTrue(TEXT("A target never hit can be hit"), CanHitAgain(-UE_BIG_NUMBER, 0.0, 0.75f));
	TestFalse(TEXT("A second hit inside the minimum interval is held back"), CanHitAgain(10.0, 10.7, 0.75f));
	TestTrue(TEXT("A hit at the minimum interval lands"), CanHitAgain(10.0, 10.75, 0.75f));

	// A breath of 3.17 s sending a sphere every 0.1 s into a target that stands still in the flame.
	const float StaggerDodgeCancel = 0.5f;
	const float MinInterval = 0.75f;
	TestTrue(TEXT("The minimum interval is longer than the stagger's dodge cancel"), MinInterval > StaggerDodgeCancel);
	double LastHit = -UE_BIG_NUMBER;
	int32 Hits = 0;
	for (double Now = 0.0; Now <= 3.17; Now += 0.1)
	{
		if (CanHitAgain(LastHit, Now, MinInterval))
		{
			LastHit = Now;
			++Hits;
		}
	}
	TestEqual(TEXT("Spheres every 0.1 s hit a still target at most every 0.8 s: 4 times in 3.17 s"), Hits, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossProjectileEmissionTest, "BossFight.Dragon.Projectile.Emission",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossProjectileEmissionTest::RunTest(const FString& Parameters)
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
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossProjectilePathTest, "BossFight.Dragon.Projectile.Path",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossProjectilePathTest::RunTest(const FString& Parameters)
{
	using namespace BFBossProjectileRules;

	const FVector Mouth(1240.f, 0.f, 260.f);
	const FVector Direction = LevelDirection(FVector(1.f, 0.f, -0.3f), true);
	TestTrue(TEXT("A level flight keeps no vertical part"), Direction.Equals(FVector::ForwardVector, 1.e-4f));
	TestTrue(TEXT("A flight that is not level keeps its pitch"), LevelDirection(FVector(1.f, 0.f, -1.f), false).Z < -0.7f);

	constexpr float Speed = 2500.f;
	constexpr float Range = 2500.f;
	TestEqual(TEXT("The sphere is small at the mouth"), StraightRadius(50.f, 150.f, Range, 0.f), 50.f);
	TestEqual(TEXT("The sphere is full size at the end of the range"), StraightRadius(50.f, 150.f, Range, Range), 150.f);
	TestFalse(TEXT("The sphere is still flying before the end of the range"), IsStraightSpent(Speed, Range, 0.99f));
	TestTrue(TEXT("The sphere is gone at the end of the range"), IsStraightSpent(Speed, Range, 1.f));

	// Spheres along the flight cover a player standing 1,500 cm ahead of the mouth, 100 cm off the line, and miss one 400 cm off it.
	const auto IsCovered = [&](const FVector& Point)
	{
		for (float Age = 0.f; Age <= 1.f; Age += 1.f / 60.f)
		{
			const FVector Center = StraightPosition(Mouth, Direction, Speed, Age);
			if (FVector::Dist(Center, Point) <= StraightRadius(50.f, 150.f, Range, Speed * Age))
			{
				return true;
			}
		}
		return false;
	};
	TestTrue(TEXT("A player on the line is hit"), IsCovered(Mouth + FVector(1500.f, 100.f, 0.f)));
	TestFalse(TEXT("A player well off the line is not"), IsCovered(Mouth + FVector(1500.f, 400.f, 0.f)));
	TestFalse(TEXT("A player past the range is not"), IsCovered(Mouth + FVector(Range + 200.f, 0.f, 0.f)));

	const FVector Start(0.f, 1200.f, 900.f);
	const FVector Landing(0.f, 250.f, 0.f);
	TestTrue(TEXT("A lob starts at the mouth"), LobPosition(Start, Landing, 300.f, 0.f).Equals(Start));
	TestTrue(TEXT("A lob ends on the landing point"), LobPosition(Start, Landing, 300.f, 1.f).Equals(Landing));
	TestEqual(TEXT("A lob rises ArcHeight above the line at its middle"), LobPosition(Start, Landing, 300.f, 0.5f).Z, 450.0 + 300.0, 1.e-3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossProjectileAimTest, "BossFight.Dragon.Projectile.Aim",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossProjectileAimTest::RunTest(const FString& Parameters)
{
	using namespace BFBossProjectileRules;

	const FVector Forward = FVector(1.f, 0.f, -1.f).GetSafeNormal();
	const FVector Inside = FVector(1.f, 0.2f, -0.9f);
	TestTrue(TEXT("A target inside the cone is aimed at directly"), AimDirection(Forward, Inside, 20.f).Equals(Inside.GetSafeNormal(), 1.e-4f));

	const FVector Outside = FVector(0.f, 1.f, 0.f);
	const FVector Clamped = AimDirection(Forward, Outside * 1500.f, 20.f);
	TestEqual(TEXT("A target outside the cone is aimed at the cone's edge"), FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(Clamped, Forward))), 20.0, 1.e-2);
	TestTrue(TEXT("The edge leans toward the target"), FVector::DotProduct(Clamped, Outside) > 0.3f);
	TestTrue(TEXT("The direction is a unit vector"), FMath::IsNearlyEqual(Clamped.Size(), 1.f, 1.e-4f));

	TestTrue(TEXT("A target behind still gets a direction on the cone's edge"),
		FMath::IsNearlyEqual(FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(AimDirection(Forward, -Forward, 20.f), Forward))), 20.f, 1.e-2f));
	TestTrue(TEXT("No target leaves the forward direction"), AimDirection(Forward, FVector::ZeroVector, 20.f).Equals(Forward, 1.e-4f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossProjectileFanTest, "BossFight.Dragon.Projectile.Fan",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossProjectileFanTest::RunTest(const FString& Parameters)
{
	using namespace BFBossProjectileRules;

	const auto Between = [](const FVector& A, const FVector& B) { return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(A, B), -1.0, 1.0))); };
	constexpr int32 Count = 7;
	constexpr float Degrees = 40.f;
	constexpr double Tolerance = 1.e-2;
	const FVector Direction = FVector(1.0, 0.0, -1.0).GetSafeNormal();
	// Not square to the direction, as a bone's axis can be.
	const FVector Side = FVector(0.3, 1.0, 0.1);
	TArray<FVector> Lines;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Lines.Add(FanDirection(Direction, Side, Degrees, Index, Count));
		TestTrue(TEXT("A line of the fan is a unit vector"), FMath::IsNearlyEqual(Lines.Last().Size(), 1.0, 1.e-6));
	}
	TestTrue(TEXT("The middle line keeps the direction"), Lines[Count / 2].Equals(Direction, 1.e-6));
	TestEqual(TEXT("The first line is half the fan away"), Between(Lines[0], Direction), Degrees / 2.0, Tolerance);
	TestEqual(TEXT("The last line is half the fan away"), Between(Lines.Last(), Direction), Degrees / 2.0, Tolerance);
	TestEqual(TEXT("The edges are the whole fan apart"), Between(Lines[0], Lines.Last()), static_cast<double>(Degrees), Tolerance);
	for (int32 Index = 1; Index < Count; ++Index)
	{
		TestEqual(FString::Printf(TEXT("Lines %d and %d are one step apart"), Index - 1, Index), Between(Lines[Index - 1], Lines[Index]), static_cast<double>(Degrees) / (Count - 1), Tolerance);
	}
	TestTrue(TEXT("The last line leaves on the side"), FVector::DotProduct(Lines.Last(), Side) > FVector::DotProduct(Lines[0], Side));

	TestTrue(TEXT("A single line keeps the direction"), FanDirection(Direction, Side, Degrees, 0, 1).Equals(Direction, 1.e-6));
	TestTrue(TEXT("A side along the direction opens no fan"), FanDirection(Direction, Direction, Degrees, 0, Count).Equals(Direction, 1.e-6));
	return true;
}

#endif
