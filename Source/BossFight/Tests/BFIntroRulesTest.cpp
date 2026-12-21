#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Player/BFIntroRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroStartRulesTest, "BossFight.Intro.Rules.Start",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroPhaseRulesTest, "BossFight.Intro.Rules.Phases",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroDarknessRulesTest, "BossFight.Intro.Rules.Darkness",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFIntroStartRulesTest::RunTest(const FString& Parameters)
{
	const auto Decide = [](float Distance, bool bDamaged, bool bPlayerDead = false, bool bBossDead = false, bool bDormant = true)
	{
		FBFIntroStartQuery Query;
		Query.bBossDead = bBossDead;
		Query.bBossDormant = bDormant;
		Query.bPlayerDead = bPlayerDead;
		Query.bBossDamaged = bDamaged;
		Query.Distance = Distance;
		Query.AwakenDistance = 2500.f;
		return BFIntroRules::DecideStart(Query);
	};
	TestTrue(TEXT("Far away: nothing starts"), Decide(2501.f, false) == EBFIntroStart::None);
	TestTrue(TEXT("At the distance: from the sleeping cuts"), Decide(2500.f, false) == EBFIntroStart::FromSleep);
	TestTrue(TEXT("A hit from far: from the cut where the boss wakes"), Decide(4000.f, true) == EBFIntroStart::FromWake);
	TestTrue(TEXT("A hit near: from the cut where the boss wakes"), Decide(300.f, true) == EBFIntroStart::FromWake);
	TestTrue(TEXT("A dead player near: the boss wakes without an intro"), Decide(300.f, false, true) == EBFIntroStart::WakeOnly);
	TestTrue(TEXT("A hit by a player that died with it: the boss wakes without an intro"), Decide(4000.f, true, true) == EBFIntroStart::WakeOnly);
	TestTrue(TEXT("A dead player far away wakes nothing"), Decide(4000.f, false, true) == EBFIntroStart::None);
	TestTrue(TEXT("A dead boss: no intro, near or hit"), Decide(300.f, false, false, true) == EBFIntroStart::Cancel && Decide(4000.f, true, true, true) == EBFIntroStart::Cancel);
	TestTrue(TEXT("A boss whose tree does not run yet: nothing starts"), Decide(300.f, true, false, false, false) == EBFIntroStart::None);
	return true;
}

bool FBFIntroPhaseRulesTest::RunTest(const FString& Parameters)
{
	struct FExpected
	{
		EBFIntroPhase Phase;
		const TCHAR* Name;
		bool bRunning;
		bool bHolds;
		bool bCanSkip;
	};
	const FExpected Table[] = {
		{ EBFIntroPhase::Waiting, TEXT("Waiting"), false, false, false },
		{ EBFIntroPhase::FadingOut, TEXT("FadingOut"), true, true, true },
		{ EBFIntroPhase::Playing, TEXT("Playing"), true, true, true },
		{ EBFIntroPhase::Ending, TEXT("Ending"), true, true, false },
		{ EBFIntroPhase::Black, TEXT("Black"), true, true, false },
		{ EBFIntroPhase::FadingIn, TEXT("FadingIn"), true, false, false },
		{ EBFIntroPhase::Done, TEXT("Done"), false, false, false },
	};
	for (const FExpected& Row : Table)
	{
		TestEqual(FString::Printf(TEXT("%s: the intro runs"), Row.Name), BFIntroRules::IsRunning(Row.Phase), Row.bRunning);
		TestEqual(FString::Printf(TEXT("%s: the player waits"), Row.Name), BFIntroRules::HoldsTheFight(Row.Phase), Row.bHolds);
		TestEqual(FString::Printf(TEXT("%s: the intro can be skipped"), Row.Name), BFIntroRules::CanSkip(Row.Phase), Row.bCanSkip);
	}
	return true;
}

bool FBFIntroDarknessRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroRules;
	constexpr float Fade = 0.4f;
	const auto Is = [this](const TCHAR* What, float Actual, float Expected) { TestEqual(What, Actual, Expected, 0.0001f); };

	Is(TEXT("Fading out darkens a quarter in a quarter of the fade"), AdvanceDarkness(0.f, EBFIntroPhase::FadingOut, 0.1f, Fade), 0.25f);
	Is(TEXT("Fading out stops at black"), AdvanceDarkness(0.9f, EBFIntroPhase::FadingOut, 0.1f, Fade), 1.f);
	Is(TEXT("The take lights up"), AdvanceDarkness(1.f, EBFIntroPhase::Playing, 0.1f, Fade), 0.75f);
	Is(TEXT("The take stays light"), AdvanceDarkness(0.f, EBFIntroPhase::Playing, 0.1f, Fade), 0.f);
	Is(TEXT("A skip while the screen still lights up darkens it from there"), AdvanceDarkness(0.6f, EBFIntroPhase::Ending, 0.1f, Fade), 0.85f);
	Is(TEXT("Black stays black"), AdvanceDarkness(1.f, EBFIntroPhase::Black, 0.1f, Fade), 1.f);
	Is(TEXT("The fight lights up"), AdvanceDarkness(1.f, EBFIntroPhase::FadingIn, 0.1f, Fade), 0.75f);
	Is(TEXT("No fade time darkens at once"), AdvanceDarkness(0.f, EBFIntroPhase::FadingOut, 0.01f, 0.f), 1.f);
	Is(TEXT("Waiting leaves the screen light"), AdvanceDarkness(0.f, EBFIntroPhase::Waiting, 0.1f, Fade), 0.f);

	TestFalse(TEXT("The take does not end before its last fade"), ShouldEnd(10.59f, 11.f, Fade));
	TestTrue(TEXT("The take ends one fade before its last frame"), ShouldEnd(10.61f, 11.f, Fade));

	TestFalse(TEXT("Black holds for its time with a ready boss"), ShouldReveal(0.49f, 0.5f, 1.5f, true));
	TestTrue(TEXT("The fight shows after that time"), ShouldReveal(0.5f, 0.5f, 1.5f, true));
	TestFalse(TEXT("Black goes on for a boss that is not ready"), ShouldReveal(1.49f, 0.5f, 1.5f, false));
	TestTrue(TEXT("But not for ever"), ShouldReveal(1.5f, 0.5f, 1.5f, false));
	return true;
}

#endif
