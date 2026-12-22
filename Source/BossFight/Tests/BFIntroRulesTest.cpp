#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Boss/BFBossIntroSettings.h"
#include "Player/BFIntroRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroStartRulesTest, "BossFight.Intro.Rules.Start",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroPhaseRulesTest, "BossFight.Intro.Rules.Phases",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroDarknessRulesTest, "BossFight.Intro.Rules.Darkness",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroEyeRulesTest, "BossFight.Intro.Rules.Eyes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroAwakenRulesTest, "BossFight.Intro.Rules.AwakenSeconds",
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

bool FBFIntroEyeRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroRules;
	const auto Is = [this](const TCHAR* What, float Actual, float Expected) { TestEqual(What, Actual, Expected, 0.0001f); };

	Is(TEXT("Before the mark the eyes are shut"), EyesOpenAlpha(-1.f, 0.15f), 0.f);
	Is(TEXT("Halfway the eyes are half open"), EyesOpenAlpha(0.075f, 0.15f), 0.5f);
	Is(TEXT("Open eyes stay open"), EyesOpenAlpha(5.f, 0.15f), 1.f);
	Is(TEXT("No time opens the eyes at once"), EyesOpenAlpha(0.f, 0.f), 1.f);

	const FBFIntroEyeLook Looks[] = { { 0.5f, FRotator(30.f, -10.f, 0.f) }, { 0.8f, FRotator(-3.f, -35.f, 0.f) } };
	const auto Look = [&Looks](float Seconds, float DartSeconds = 0.1f) { return EyeLook(Looks, Seconds, DartSeconds); };
	TestTrue(TEXT("Before the first look the eyeballs are the clip's"), Look(0.5f).IsNearlyZero());
	TestTrue(TEXT("Halfway to the first look"), Look(0.55f).Equals(FRotator(15.f, -5.f, 0.f), 0.001f));
	TestTrue(TEXT("The first look stays"), Look(0.61f).Equals(Looks[0].Rotation, 0.001f) && Look(0.8f).Equals(Looks[0].Rotation, 0.001f));
	TestTrue(TEXT("Halfway from the first look to the second"), Look(0.85f).Equals(FRotator(13.5f, -22.5f, 0.f), 0.001f));
	TestTrue(TEXT("The last look stays"), Look(9.f).Equals(Looks[1].Rotation, 0.001f));
	TestTrue(TEXT("No time turns the eyeballs at once"), Look(0.5f, 0.f).Equals(Looks[0].Rotation, 0.001f));
	TestTrue(TEXT("Without looks the eyeballs are the clip's"), EyeLook({}, 9.f, 0.1f).IsNearlyZero());
	return true;
}

bool FBFIntroAwakenRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroRules;
	const auto Is = [this](const TCHAR* What, float Actual, float Expected) { TestEqual(What, Actual, Expected, 0.0001f); };

	Is(TEXT("Before the boss wakes the montage waits at its start"), AwakenSeconds(-0.5f, 6.f, 0.8f), 0.f);
	Is(TEXT("The montage runs slowly first"), AwakenSeconds(5.f, 6.f, 0.8f), 4.f);
	Is(TEXT("From then on it runs at its own speed"), AwakenSeconds(8.f, 6.f, 0.8f), 6.8f);
	Is(TEXT("Without a slow part it runs with the take"), AwakenSeconds(5.f, TNumericLimits<float>::Max(), 1.f), 5.f);

	Is(TEXT("As black begins the montage is one black screen early"), ResumeAwakenFrom(7.5f, 0.f, 0.5f), 7.f);
	Is(TEXT("Later in the black screen it is less early"), ResumeAwakenFrom(7.5f, 0.2f, 0.5f), 7.2f);
	Is(TEXT("After the black screen's time it is there"), ResumeAwakenFrom(7.5f, 0.9f, 0.5f), 7.5f);
	return true;
}

#endif
