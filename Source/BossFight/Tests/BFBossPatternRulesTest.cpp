#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Boss/BFBossPatternRules.h"

namespace BFBossPatternRulesTestData
{
	TArray<FBFBossPatternRule> MakeRules()
	{
		FBFBossPatternRule ClawSwipe;
		ClawSwipe.Name = TEXT("RightClawSwipe");
		ClawSwipe.MinDistance = 0.f;
		ClawSwipe.MaxDistance = 1232.f;
		ClawSwipe.MaxAngle = 45.f;
		ClawSwipe.Cooldown = 2.f;
		ClawSwipe.Weight = 2.f;

		FBFBossPatternRule TailSwipe;
		TailSwipe.Name = TEXT("TailSwipeDouble");
		TailSwipe.MinDistance = 0.f;
		TailSwipe.MaxDistance = 2733.f;
		TailSwipe.MaxAngle = 180.f;
		TailSwipe.Cooldown = 6.f;
		TailSwipe.Weight = 1.f;
		return { ClawSwipe, TailSwipe };
	}

	FBFBossPatternContext MakeContext(float Distance, float SignedYaw, double Now, double ClawSwipeUsed = -UE_BIG_NUMBER, double TailSwipeUsed = -UE_BIG_NUMBER)
	{
		FBFBossPatternContext Context;
		Context.Distance = Distance;
		Context.SignedYaw = SignedYaw;
		Context.Now = Now;
		Context.LastUsedTimes = { ClawSwipeUsed, TailSwipeUsed };
		return Context;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossPatternRulesTest, "BossFight.Dragon.Pattern.Selection",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossPatternRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFBossPatternRules;
	using namespace BFBossPatternRulesTestData;

	const TArray<FBFBossPatternRule> Rules = MakeRules();
	TestTrue(TEXT("The claw swipe is in range in front"), IsInRange(Rules[0], 900.f, -30.f));
	TestFalse(TEXT("The claw swipe is out of range beside"), IsInRange(Rules[0], 900.f, 90.f));
	TestFalse(TEXT("The claw swipe is out of range far away"), IsInRange(Rules[0], 1500.f, 0.f));
	TestFalse(TEXT("A pattern is not ready inside its cooldown"), IsReady(Rules[0], 10.0, 11.5));
	TestTrue(TEXT("A pattern is ready after its cooldown"), IsReady(Rules[0], 10.0, 12.0));

	FRandomStream Random(12345);
	const FBFBossPatternChoice Beside = SelectPattern(Rules, MakeContext(900.f, 100.f, 0.0), Random);
	TestEqual(TEXT("Only the double tail swipe covers the side"), Beside.Index, 1);
	TestTrue(TEXT("The reason names the claw swipe as out of range"), Beside.Reason.Contains(TEXT("RightClawSwipe out_of_range")));

	const FBFBossPatternChoice Cooling = SelectPattern(Rules, MakeContext(900.f, 0.f, 3.0, 2.0, -UE_BIG_NUMBER), Random);
	TestEqual(TEXT("The claw swipe on cooldown leaves the double tail swipe"), Cooling.Index, 1);
	TestTrue(TEXT("The reason names the cooldown"), Cooling.Reason.Contains(TEXT("RightClawSwipe cooldown")));

	TestTrue(TEXT("A pattern is eligible in front"), HasEligiblePattern(Rules, MakeContext(900.f, 0.f, 0.0)));
	TestFalse(TEXT("Nothing is eligible out of every range"), HasEligiblePattern(Rules, MakeContext(5000.f, 0.f, 0.0)));
	TestFalse(TEXT("Nothing is eligible when every pattern in range is cooling"), HasEligiblePattern(Rules, MakeContext(900.f, 0.f, 3.0, 2.0, 1.0)));
	TestTrue(TEXT("The double tail swipe stays eligible beside while the claw swipe cools"), HasEligiblePattern(Rules, MakeContext(900.f, 120.f, 3.0, 2.0)));

	const int32 SeedBeforeNone = Random.GetCurrentSeed();
	const FBFBossPatternChoice None = SelectPattern(Rules, MakeContext(5000.f, 0.f, 0.0), Random);
	TestEqual(TEXT("Nothing is chosen out of every range"), None.Index, static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("No candidate draws no random number"), Random.GetCurrentSeed(), SeedBeforeNone);
	TestTrue(TEXT("The empty choice still gives a reason for each pattern"), None.Reason.Contains(Rules[0].Name.ToString()) && None.Reason.Contains(Rules[1].Name.ToString()));

	constexpr int32 ReplayCount = 100;
	FRandomStream Seeded(777);
	int32 ClawSwipeCount = 0;
	TArray<int32> FirstPicks;
	for (int32 Round = 0; Round < 3000; ++Round)
	{
		const int32 Index = SelectPattern(Rules, MakeContext(900.f, 0.f, 0.0), Seeded).Index;
		ClawSwipeCount += Index == 0 ? 1 : 0;
		if (FirstPicks.Num() < ReplayCount)
		{
			FirstPicks.Add(Index);
		}
	}
	TestTrue(TEXT("Weights 2 to 1 pick the claw swipe about two thirds of the time"), FMath::Abs(ClawSwipeCount / 3000.f - 2.f / 3.f) < 0.03f);

	FRandomStream Replay(777);
	int32 Mismatches = 0;
	for (int32 Round = 0; Round < FirstPicks.Num(); ++Round)
	{
		Mismatches += SelectPattern(Rules, MakeContext(900.f, 0.f, 0.0), Replay).Index != FirstPicks[Round] ? 1 : 0;
	}
	TestEqual(TEXT("The first picks are recorded"), FirstPicks.Num(), ReplayCount);
	TestTrue(TEXT("The first picks hold both patterns"), FirstPicks.Contains(0) && FirstPicks.Contains(1));
	TestEqual(TEXT("The same seed replays the same 100 picks"), Mismatches, 0);

	TArray<FBFBossPatternRule> Muted = Rules;
	Muted[0].TargetTagMultiplier = 0.f;
	TestEqual(TEXT("A zero target tag multiplier removes the pattern"), SelectPattern(Muted, MakeContext(900.f, 0.f, 0.0), Random).Index, 1);

	FRandomStream RecoverRandom(5);
	for (int32 Round = 0; Round < 50; ++Round)
	{
		const float Seconds = RollRecoverSeconds(1.f, 2.f, RecoverRandom);
		TestTrue(TEXT("Recover time stays inside its range"), Seconds >= 1.f && Seconds <= 2.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossPatternDwellTest, "BossFight.Dragon.Pattern.Dwell",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossPatternDwellTest::RunTest(const FString& Parameters)
{
	using namespace BFBossPatternRules;

	FBFBossPatternRule Fireballs;
	Fireballs.Name = TEXT("RearingFireballs");
	Fireballs.MaxDistance = 950.f;
	Fireballs.MaxAngle = 180.f;
	Fireballs.Cooldown = 4.f;
	Fireballs.MinDwell = 3.f;
	const TArray<FBFBossPatternRule> Rules{ Fireballs };

	FBFBossPatternContext Context;
	Context.Distance = 400.f;
	Context.Now = 100.0;
	Context.LastUsedTimes = { -UE_BIG_NUMBER };

	Context.DwellSeconds = { 2.9f };
	FRandomStream Random(3);
	const FBFBossPatternChoice Short = SelectPattern(Rules, Context, Random);
	TestEqual(TEXT("A dwell under the minimum leaves the pattern out"), Short.Index, INDEX_NONE);
	TestTrue(TEXT("The reason names the short dwell"), Short.Reason.Contains(TEXT("RearingFireballs dwell_short(2.90/3.00s)")));
	TestFalse(TEXT("The eligibility check agrees"), HasEligiblePattern(Rules, Context));

	Context.DwellSeconds = { 3.f };
	const FBFBossPatternChoice Long = SelectPattern(Rules, Context, Random);
	TestEqual(TEXT("A dwell at the minimum makes the pattern a candidate"), Long.Index, 0);
	TestTrue(TEXT("The reason logs the dwell"), Long.Reason.Contains(TEXT("dwell=3.00")));
	TestTrue(TEXT("The eligibility check agrees"), HasEligiblePattern(Rules, Context));

	Context.DwellSeconds.Reset();
	TestFalse(TEXT("A missing dwell counts as 0"), HasEligiblePattern(Rules, Context));

	FBFBossPatternRule NoDwell = Fireballs;
	NoDwell.MinDwell = 0.f;
	TestTrue(TEXT("A minimum of 0 needs no dwell"), HasEligiblePattern({ NoDwell }, Context));

	float Dwell = 0.f;
	for (int32 Tick = 0; Tick < 30; ++Tick)
	{
		Dwell = AdvanceDwell(Dwell, true, 0.1f);
	}
	TestEqual(TEXT("Dwell adds up while the target stays in range"), Dwell, 3.f, 1.e-4f);
	Dwell = AdvanceDwell(Dwell, false, 0.1f);
	TestEqual(TEXT("Leaving the range starts the count again from 0"), Dwell, 0.f);
	TestEqual(TEXT("The count grows again after coming back"), AdvanceDwell(Dwell, true, 0.25f), 0.25f);
	TestTrue(TEXT("HasDwelled compares with the minimum"), HasDwelled(Fireballs, 3.f) && !HasDwelled(Fireballs, 2.99f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossOptionalLinkTest, "BossFight.Dragon.Pattern.OptionalLink",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossOptionalLinkTest::RunTest(const FString& Parameters)
{
	using namespace BFBossPatternRules;

	// RearingFireballs lays Loop down three times and may skip the third: a taken link is 2 fireballs, a skipped one 3.
	TArray<int32> FireballsBySeed;
	int32 Twos = 0;
	for (int32 Seed = 1; Seed <= 200; ++Seed)
	{
		FRandomStream Random(Seed);
		const int32 Count = RollOptionalLink(0.5f, Random) ? 2 : 3;
		FireballsBySeed.Add(Count);
		Twos += Count == 2 ? 1 : 0;
	}
	int32 Mismatches = 0;
	for (int32 Seed = 1; Seed <= 200; ++Seed)
	{
		FRandomStream Replay(Seed);
		Mismatches += (RollOptionalLink(0.5f, Replay) ? 2 : 3) != FireballsBySeed[Seed - 1] ? 1 : 0;
	}
	TestEqual(TEXT("The same seed gives the same fireball count"), Mismatches, 0);
	TestTrue(TEXT("Seeds give both 2 and 3 fireballs about half and half"), Twos > 70 && Twos < 130);

	FRandomStream Random(9);
	bool bAnyTaken = false;
	for (int32 Round = 0; Round < 50; ++Round)
	{
		bAnyTaken |= RollOptionalLink(0.f, Random);
	}
	TestFalse(TEXT("A chance of 0 never takes the link"), bAnyTaken);
	return true;
}

#endif
