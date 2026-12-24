#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "UI/BFResultBannerRules.h"
#include "UI/BFResultBannerViewModel.h"
#include "UI/BFResultMenuViewModel.h"
#include "UI/BFResultSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFResultBannerOpacityTest, "BossFight.UI.ResultBanner.Rules.Opacity",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFResultPhaseTest, "BossFight.UI.ResultBanner.Rules.Phase",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFResultMenuViewModelTest, "BossFight.UI.ResultMenu.ViewModel",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFResultBannerTestData
{
	constexpr float Tolerance = 0.0001f;

	FBFResultBannerTiming MakeTiming()
	{
		FBFResultBannerTiming Timing;
		Timing.DelaySeconds = 1.f;
		Timing.FadeInSeconds = 0.5f;
		Timing.HoldSeconds = 2.f;
		Timing.FadeOutSeconds = 1.f;
		return Timing;
	}

	FBFResultMenuTiming MakeMenuTiming()
	{
		FBFResultMenuTiming Timing;
		Timing.BlackoutSeconds = 1.f;
		Timing.PromptFadeInSeconds = 0.4f;
		return Timing;
	}
}

bool FBFResultBannerOpacityTest::RunTest(const FString& Parameters)
{
	using namespace BFResultBannerTestData;
	using namespace BFResultBannerRules;
	const FBFResultBannerTiming Timing = MakeTiming();

	TestEqual(TEXT("Hidden at the result"), GetOpacity(Timing, 0.f), 0.f, Tolerance);
	TestEqual(TEXT("Hidden through the delay"), GetOpacity(Timing, 0.99f), 0.f, Tolerance);
	TestEqual(TEXT("Half way through the fade-in"), GetOpacity(Timing, 1.25f), 0.5f, Tolerance);
	TestEqual(TEXT("Full at the end of the fade-in"), GetOpacity(Timing, 1.5f), 1.f, Tolerance);
	TestEqual(TEXT("Full through the hold"), GetOpacity(Timing, 3.49f), 1.f, Tolerance);
	TestEqual(TEXT("A quarter left near the end of the fade-out"), GetOpacity(Timing, 4.25f), 0.25f, Tolerance);
	TestEqual(TEXT("Gone at the end"), GetOpacity(Timing, 4.5f), 0.f, Tolerance);
	TestEqual(TEXT("Gone after the end"), GetOpacity(Timing, 10.f), 0.f, Tolerance);

	FBFResultBannerTiming Cut;
	Cut.HoldSeconds = 1.f;
	TestEqual(TEXT("No fade-in: full at once"), GetOpacity(Cut, 0.f), 1.f, Tolerance);
	TestEqual(TEXT("No fade-out: gone at once after the hold"), GetOpacity(Cut, 1.f), 0.f, Tolerance);
	TestEqual(TEXT("All zero: never shown"), GetOpacity(FBFResultBannerTiming(), 0.f), 0.f, Tolerance);

	TestEqual(TEXT("The text's start scale before the fade-in"), GetTextScale(Timing, 0.9f, 1.1f, 0.5f), 0.9f, Tolerance);
	TestEqual(TEXT("The text's scale half way between fade-in start and fade-out end"), GetTextScale(Timing, 0.9f, 1.1f, 2.75f), 1.f, Tolerance);
	TestEqual(TEXT("The text's end scale after the end"), GetTextScale(Timing, 0.9f, 1.1f, 9.f), 1.1f, Tolerance);
	TestEqual(TEXT("No shown time: the text's end scale"), GetTextScale(FBFResultBannerTiming(), 0.9f, 1.1f, 0.f), 1.1f, Tolerance);

	TestFalse(TEXT("Not finished before the delay, fade-in, hold and fade-out are over"), IsFinished(Timing, 4.49f));
	TestTrue(TEXT("Finished once they are over"), IsFinished(Timing, 4.5f));
	TestFalse(TEXT("The menu waits for the menu delay"), IsMenuDue(Timing, 0.5f, 4.9f));
	TestTrue(TEXT("The menu opens after the menu delay"), IsMenuDue(Timing, 0.5f, 5.f));
	TestTrue(TEXT("No menu delay: the menu opens when the banner ends"), IsMenuDue(Timing, 0.f, 4.5f));

	FBFResultBannerStyle Style;
	Style.HoldSeconds = 1.f;
	UBFResultBannerViewModel* ViewModel = NewObject<UBFResultBannerViewModel>();
	ViewModel->Play(Style);
	ViewModel->Advance(0.5f);
	TestTrue(TEXT("A playing banner is on screen"), ViewModel->IsVisible());
	ViewModel->Stop();
	TestFalse(TEXT("Stop hides the banner at once"), ViewModel->IsVisible());
	TestFalse(TEXT("A stopped banner is not finished"), ViewModel->IsFinished());
	return true;
}

bool FBFResultPhaseTest::RunTest(const FString& Parameters)
{
	using namespace BFResultBannerTestData;
	using namespace BFResultBannerRules;
	const FBFResultBannerTiming Timing = MakeTiming();
	const float MenuDelay = 0.5f;
	const float MenuDue = GetTotalSeconds(Timing) + MenuDelay;

	// The boss's death starts the victory only while the player lives and neither the death banner nor its menu is up.
	TestTrue(TEXT("Victory from no result with the player alive"), ShouldStartVictory(EBFResultPhase::None, false));
	TestFalse(TEXT("No victory when the player is dead"), ShouldStartVictory(EBFResultPhase::None, true));
	TestFalse(TEXT("No victory while the death banner runs"), ShouldStartVictory(EBFResultPhase::Death, false));
	TestFalse(TEXT("No victory while the death banner runs and the player is dead"), ShouldStartVictory(EBFResultPhase::Death, true));
	TestFalse(TEXT("No victory on the result menu after a death"), ShouldStartVictory(EBFResultPhase::DeathMenu, false));
	TestFalse(TEXT("No victory on the result menu after a death with the player dead"), ShouldStartVictory(EBFResultPhase::DeathMenu, true));

	// The player's death wins over every phase: it covers the victory banner and replaces the result menu.
	TestTrue(TEXT("Death from no result"), GetPhaseAfterPlayerDeath(EBFResultPhase::None) == EBFResultPhase::Death);
	TestTrue(TEXT("Death covers the victory banner"), GetPhaseAfterPlayerDeath(EBFResultPhase::Victory) == EBFResultPhase::Death);
	TestTrue(TEXT("Death replaces the result menu"), GetPhaseAfterPlayerDeath(EBFResultPhase::VictoryMenu) == EBFResultPhase::Death);
	TestTrue(TEXT("Death stays death"), GetPhaseAfterPlayerDeath(EBFResultPhase::Death) == EBFResultPhase::Death);

	// The menu opens once, from either banner, and only when it is due (spec Q-025 AC1).
	TestFalse(TEXT("No menu before it is due"), ShouldOpenMenu(EBFResultPhase::Victory, Timing, MenuDelay, MenuDue - 0.01f));
	TestTrue(TEXT("The menu opens from the victory banner when due"), ShouldOpenMenu(EBFResultPhase::Victory, Timing, MenuDelay, MenuDue));
	TestFalse(TEXT("No second menu once it is open"), ShouldOpenMenu(EBFResultPhase::VictoryMenu, Timing, MenuDelay, MenuDue + 1.f));
	TestFalse(TEXT("No menu after the death banner before it is due"), ShouldOpenMenu(EBFResultPhase::Death, Timing, MenuDelay, MenuDue - 0.01f));
	TestTrue(TEXT("The menu opens from the death banner when due"), ShouldOpenMenu(EBFResultPhase::Death, Timing, MenuDelay, MenuDue));
	TestFalse(TEXT("No second menu once it is open after a death"), ShouldOpenMenu(EBFResultPhase::DeathMenu, Timing, MenuDelay, MenuDue + 1.f));
	TestFalse(TEXT("No menu without a result"), ShouldOpenMenu(EBFResultPhase::None, Timing, MenuDelay, MenuDue + 1.f));
	TestTrue(TEXT("The menu from the victory banner is the victory's"), GetMenuPhase(EBFResultPhase::Victory) == EBFResultPhase::VictoryMenu);
	TestTrue(TEXT("The menu from the death banner is the death's"), GetMenuPhase(EBFResultPhase::Death) == EBFResultPhase::DeathMenu);
	return true;
}

bool FBFResultMenuViewModelTest::RunTest(const FString& Parameters)
{
	using namespace BFResultBannerTestData;
	UBFResultMenuViewModel* ViewModel = NewObject<UBFResultMenuViewModel>();
	int32 Retries = 0;
	int32 Titles = 0;
	int32 PromptStarts = 0;
	int32 ChoiceOpenings = 0;
	ViewModel->OnPromptStarted.AddLambda([&PromptStarts]() { ++PromptStarts; });
	ViewModel->OnChoiceOpened.AddLambda([&ChoiceOpenings]() { ++ChoiceOpenings; });
	ViewModel->OnRetryRequested.AddLambda([&Retries]() { ++Retries; });
	ViewModel->OnTitleRequested.AddLambda([&Titles]() { ++Titles; });

	TestFalse(TEXT("Closed at first"), ViewModel->IsOpen());
	ViewModel->RequestRetry();
	TestEqual(TEXT("A closed menu takes no choice"), Retries, 0);

	ViewModel->Open(MakeMenuTiming());
	TestEqual(TEXT("No blackout at the opening"), ViewModel->GetBlackoutOpacity(), 0.f, Tolerance);
	TestEqual(TEXT("No band at the opening"), ViewModel->GetPromptOpacity(), 0.f, Tolerance);
	for (int32 Step = 0; Step < 10; ++Step)
	{
		ViewModel->Advance(0.05f);
	}
	TestEqual(TEXT("Half black after 0.5 s"), ViewModel->GetBlackoutOpacity(), 0.5f, 0.001f);
	ViewModel->RequestRetry();
	ViewModel->RequestTitle();
	TestEqual(TEXT("The retry is dropped during the blackout"), Retries, 0);
	TestEqual(TEXT("The title is dropped during the blackout"), Titles, 0);
	TestEqual(TEXT("The band has not started in the blackout"), PromptStarts, 0);
	for (int32 Step = 0; Step < 14; ++Step)
	{
		ViewModel->Advance(0.05f);
	}
	TestEqual(TEXT("Half the band after 1.2 s"), ViewModel->GetPromptOpacity(), 0.5f, 0.001f);
	TestEqual(TEXT("The band starts once, while it fades in"), PromptStarts, 1);
	TestFalse(TEXT("No choice while the band fades in"), ViewModel->CanChoose());
	TestEqual(TEXT("The choice is not opened while the band fades in"), ChoiceOpenings, 0);
	ViewModel->RequestRetry();
	ViewModel->RequestTitle();
	TestEqual(TEXT("The retry is dropped while the band fades in"), Retries, 0);
	TestEqual(TEXT("The title is dropped while the band fades in"), Titles, 0);
	for (int32 Step = 0; Step < 6; ++Step)
	{
		ViewModel->Advance(0.05f);
	}
	TestEqual(TEXT("Black after 1.5 s"), ViewModel->GetBlackoutOpacity(), 1.f, 0.001f);
	TestEqual(TEXT("The whole band after 1.5 s"), ViewModel->GetPromptOpacity(), 1.f, 0.001f);
	TestTrue(TEXT("The menu takes a choice after 1.5 s"), ViewModel->CanChoose());
	TestEqual(TEXT("The choice opens once when the band is fully shown"), ChoiceOpenings, 1);
	ViewModel->Advance(0.05f);
	TestEqual(TEXT("The choice opens only once"), ChoiceOpenings, 1);
	TestEqual(TEXT("The band starts only once"), PromptStarts, 1);
	ViewModel->RequestRetry();
	ViewModel->RequestTitle();
	TestEqual(TEXT("The retry goes through"), Retries, 1);
	TestEqual(TEXT("The title goes through"), Titles, 1);

	ViewModel->Close();
	TestFalse(TEXT("Closed"), ViewModel->IsOpen());
	TestEqual(TEXT("Closing clears the blackout"), ViewModel->GetBlackoutOpacity(), 0.f, Tolerance);
	TestEqual(TEXT("Closing hides the band"), ViewModel->GetPromptOpacity(), 0.f, Tolerance);
	ViewModel->RequestRetry();
	TestEqual(TEXT("A closed menu takes no choice after a close"), Retries, 1);

	ViewModel->Open(MakeMenuTiming());
	TestEqual(TEXT("Opened again: the blackout starts from clear"), ViewModel->GetBlackoutOpacity(), 0.f, Tolerance);
	TestFalse(TEXT("Opened again: no choice before the band"), ViewModel->CanChoose());
	for (int32 Step = 0; Step < 30; ++Step)
	{
		ViewModel->Advance(0.05f);
	}
	TestEqual(TEXT("Opened again: the choice opens again"), ChoiceOpenings, 2);
	TestEqual(TEXT("Opened again: the band starts again"), PromptStarts, 2);

	ViewModel->Open(MakeMenuTiming());
	ViewModel->Advance(0.05f);
	ViewModel->Close();
	ViewModel->Advance(30.f);
	TestEqual(TEXT("Closed in the blackout: the band never starts"), PromptStarts, 2);
	ViewModel->Open(MakeMenuTiming());
	ViewModel->Advance(1.39f);
	TestFalse(TEXT("No choice just before the band is fully shown"), ViewModel->CanChoose());
	ViewModel->Advance(0.0101f);
	TestTrue(TEXT("A choice as soon as the band is fully shown"), ViewModel->CanChoose());
	ViewModel->Open(FBFResultMenuTiming());
	TestEqual(TEXT("No blackout time: black at once"), ViewModel->GetBlackoutOpacity(), 1.f, Tolerance);
	TestEqual(TEXT("No fade-in time: the whole band at once"), ViewModel->GetPromptOpacity(), 1.f, Tolerance);
	TestTrue(TEXT("No blackout and no fade-in time: a choice at once"), ViewModel->CanChoose());
	ViewModel->Advance(0.05f);
	TestEqual(TEXT("No blackout and no fade-in time: the band starts on the first advance"), PromptStarts, 4);
	return true;
}

#endif
