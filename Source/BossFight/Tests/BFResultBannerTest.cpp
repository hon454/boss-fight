#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Sound/SoundBase.h"
#include "UI/BFResultBannerRules.h"
#include "UI/BFResultBannerViewModel.h"
#include "UI/BFResultMenuViewModel.h"
#include "UI/BFResultSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFResultBannerOpacityTest, "BossFight.UI.ResultBanner.Rules.Opacity",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFResultBannerTextScaleTest, "BossFight.UI.ResultBanner.Rules.TextScale",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFResultBannerEndTest, "BossFight.UI.ResultBanner.Rules.EndAndMenu",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFResultPhaseTest, "BossFight.UI.ResultBanner.Rules.Phase",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFResultBannerViewModelTest, "BossFight.UI.ResultBanner.ViewModel",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFResultSettingsAssetTest, "BossFight.UI.ResultBanner.SettingsAsset",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFResultMenuPresenceTest, "BossFight.UI.ResultMenu.Rules.Presence",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFResultMenuViewModelTest, "BossFight.UI.ResultMenu.ViewModel",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFResultBannerTestData
{
	const TCHAR* SettingsPath = TEXT("/Game/_BossFight/UI/Result/DA_ResultScreen.DA_ResultScreen");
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
	using BFResultBannerRules::GetOpacity;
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
	return true;
}

bool FBFResultBannerTextScaleTest::RunTest(const FString& Parameters)
{
	using namespace BFResultBannerTestData;
	using BFResultBannerRules::GetTextScale;
	const FBFResultBannerTiming Timing = MakeTiming();

	TestEqual(TEXT("Start scale before the fade-in"), GetTextScale(Timing, 0.9f, 1.1f, 0.5f), 0.9f, Tolerance);
	TestEqual(TEXT("Half way between fade-in start and fade-out end"), GetTextScale(Timing, 0.9f, 1.1f, 2.75f), 1.f, Tolerance);
	TestEqual(TEXT("End scale at the end"), GetTextScale(Timing, 0.9f, 1.1f, 4.5f), 1.1f, Tolerance);
	TestEqual(TEXT("End scale after the end"), GetTextScale(Timing, 0.9f, 1.1f, 9.f), 1.1f, Tolerance);
	TestEqual(TEXT("No shown time: end scale"), GetTextScale(FBFResultBannerTiming(), 0.9f, 1.1f, 0.f), 1.1f, Tolerance);
	return true;
}

bool FBFResultBannerEndTest::RunTest(const FString& Parameters)
{
	using namespace BFResultBannerTestData;
	const FBFResultBannerTiming Timing = MakeTiming();

	TestEqual(TEXT("Total is delay + fade-in + hold + fade-out"), BFResultBannerRules::GetTotalSeconds(Timing), 4.5f, Tolerance);
	TestFalse(TEXT("Not finished before the total"), BFResultBannerRules::IsFinished(Timing, 4.49f));
	TestTrue(TEXT("Finished at the total"), BFResultBannerRules::IsFinished(Timing, 4.5f));
	TestFalse(TEXT("The menu waits for the menu delay"), BFResultBannerRules::IsMenuDue(Timing, 0.5f, 4.9f));
	TestTrue(TEXT("The menu opens after the menu delay"), BFResultBannerRules::IsMenuDue(Timing, 0.5f, 5.f));
	TestTrue(TEXT("No menu delay: the menu opens when the banner ends"), BFResultBannerRules::IsMenuDue(Timing, 0.f, 4.5f));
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

bool FBFResultBannerViewModelTest::RunTest(const FString& Parameters)
{
	using namespace BFResultBannerTestData;
	const FBFResultBannerTiming Timing = MakeTiming();
	FBFResultBannerStyle Style;
	Style.Text = FText::FromString(TEXT("TEST"));
	Style.BandHeight = 0.2f;
	Style.DelaySeconds = Timing.DelaySeconds;
	Style.FadeInSeconds = Timing.FadeInSeconds;
	Style.HoldSeconds = Timing.HoldSeconds;
	Style.FadeOutSeconds = Timing.FadeOutSeconds;

	UBFResultBannerViewModel* ViewModel = NewObject<UBFResultBannerViewModel>();
	TestFalse(TEXT("Hidden before playing"), ViewModel->IsVisible());
	ViewModel->Play(Style);
	TestTrue(TEXT("Playing"), ViewModel->IsPlaying());
	TestFalse(TEXT("Hidden through the delay"), ViewModel->IsVisible());
	for (int32 Step = 0; Step < 30; ++Step)
	{
		ViewModel->Advance(0.05f);
	}
	TestTrue(TEXT("Visible after 1.5 s"), ViewModel->IsVisible());
	TestEqual(TEXT("Full after 1.5 s"), ViewModel->GetOpacity(), 1.f, 0.001f);
	for (int32 Step = 0; Step < 61; ++Step)
	{
		ViewModel->Advance(0.05f);
	}
	TestFalse(TEXT("Hidden after the total"), ViewModel->IsVisible());
	TestTrue(TEXT("Finished after the total"), ViewModel->IsFinished());
	TestFalse(TEXT("No longer playing"), ViewModel->IsPlaying());

	ViewModel->Play(Style);
	for (int32 Step = 0; Step < 40; ++Step)
	{
		ViewModel->Advance(0.05f);
	}
	ViewModel->Stop();
	TestFalse(TEXT("Stop hides the banner at once"), ViewModel->IsVisible());
	TestFalse(TEXT("A stopped banner is not finished"), ViewModel->IsFinished());
	return true;
}

bool FBFResultSettingsAssetTest::RunTest(const FString& Parameters)
{
	using namespace BFResultBannerTestData;
	const UBFResultSettings* Settings = LoadObject<UBFResultSettings>(nullptr, SettingsPath);
	if (!TestNotNull(TEXT("DA_ResultScreen loads"), Settings))
	{
		return false;
	}
	TestEqual(TEXT("Death text"), Settings->DeathBanner.Text.ToString(), FString(TEXT("YOU DIED")));
	TestEqual(TEXT("Victory text"), Settings->VictoryBanner.Text.ToString(), FString(TEXT("VICTORY ACHIEVED")));
	TestFalse(TEXT("The retry label is set"), Settings->RetryLabel.IsEmpty());
	for (const FBFResultBannerStyle* Style : { &Settings->DeathBanner, &Settings->VictoryBanner })
	{
		const FString Name = Style->Text.ToString();
		TestTrue(Name + TEXT(": the banner shows for some time"), Style->HoldSeconds + Style->FadeInSeconds > 0.f);
		TestNotNull(*(Name + TEXT(": the font has a face")), Style->Font.FontObject.Get());
		TestTrue(Name + TEXT(": the font size is above 0"), Style->Font.Size > 0.f);
		TestTrue(Name + TEXT(": the band is visible"), Style->BandHeight > 0.f && Style->BandColor.A > 0.f);
		TestTrue(Name + TEXT(": the text is visible"), Style->TextColor.A > 0.f);
	}

	// Spec Q-021 AC1 and AC2: the start values of the result menu's blackout, prompt band and prompt.
	TestEqual(TEXT("Blackout time"), Settings->BlackoutSeconds, 1.f, Tolerance);
	TestEqual(TEXT("Prompt band fade-in"), Settings->PromptFadeInSeconds, 0.4f, Tolerance);
	TestEqual(TEXT("Prompt"), Settings->PromptText.ToString(), FString(TEXT("Choose where to go")));

	// Spec Q-024 AC3: the sounds the user chose on 2026-12-21, told apart by their lengths, and the start value of the fade-out.
	struct FChosenSound
	{
		const FBFResultBannerStyle* Style;
		const TCHAR* Sound;
		float Seconds;
	};
	for (const FChosenSound& Want : { FChosenSound{ &Settings->DeathBanner, TEXT("SW_UI_Result_Death"), 8.346f }, FChosenSound{ &Settings->VictoryBanner, TEXT("SW_UI_Result_Victory"), 5.902f } })
	{
		const FString Name = Want.Style->Text.ToString();
		if (TestNotNull(*(Name + TEXT(": the banner has a sound")), Want.Style->Sound.Get()))
		{
			TestEqual(Name + TEXT(": the sound"), Want.Style->Sound->GetName(), FString(Want.Sound));
			TestEqual(Name + TEXT(": the sound's length"), Want.Style->Sound->GetDuration(), Want.Seconds, 0.01f);
		}
		TestTrue(Name + TEXT(": the sound is heard"), Want.Style->SoundVolume > 0.f);
	}
	TestEqual(TEXT("Fade-out of a cut sound"), Settings->SoundFadeOutSeconds, 0.5f, Tolerance);

	// Spec Q-015 AC4: the banners are candidate B, which the user chose on 2026-12-21 (docs/game-rules.md "승리"). Spec Q-029 moved
	// the victory's delay behind the dragon's fall; BossFight.Dragon.AI.DeathFallsBeforeVictoryBanner holds the two together.
	struct FCandidate
	{
		const TCHAR* Name;
		const FBFResultBannerStyle* Style;
		float FontSize;
		FColor TextColor;
		float StartScale;
		float EndScale;
		float Delay;
		float FadeIn;
		float Hold;
		float FadeOut;
	};
	const FCandidate CandidateB[] = {
		{ TEXT("Death"), &Settings->DeathBanner, 72.f, FColor(160, 20, 24), 0.95f, 1.1f, 1.f, 1.2f, 1.8f, 1.f },
		{ TEXT("Victory"), &Settings->VictoryBanner, 72.f, FColor(230, 200, 100), 1.f, 1.08f, 6.5f, 0.5f, 3.f, 0.6f },
	};
	for (const FCandidate& Want : CandidateB)
	{
		const FString Name = FString(Want.Name) + TEXT(" banner (candidate B)");
		const FBFResultBannerStyle& Style = *Want.Style;
		const FLinearColor TextColor(Want.TextColor);
		TestEqual(Name + TEXT(": font size"), Style.Font.Size, Want.FontSize, Tolerance);
		TestTrue(FString::Printf(TEXT("%s: text colour %s is sRGB %s"), *Name, *Style.TextColor.ToString(), *Want.TextColor.ToString()),
			Style.TextColor.Equals(TextColor, 0.001f));
		TestEqual(Name + TEXT(": text start scale"), Style.TextStartScale, Want.StartScale, Tolerance);
		TestEqual(Name + TEXT(": text end scale"), Style.TextEndScale, Want.EndScale, Tolerance);
		TestTrue(FString::Printf(TEXT("%s: band colour %s is opaque black"), *Name, *Style.BandColor.ToString()), Style.BandColor.Equals(FLinearColor::Black, 0.001f));
		TestEqual(Name + TEXT(": band height"), Style.BandHeight, 0.19f, Tolerance);
		TestEqual(Name + TEXT(": delay"), Style.DelaySeconds, Want.Delay, Tolerance);
		TestEqual(Name + TEXT(": fade-in"), Style.FadeInSeconds, Want.FadeIn, Tolerance);
		TestEqual(Name + TEXT(": hold"), Style.HoldSeconds, Want.Hold, Tolerance);
		TestEqual(Name + TEXT(": fade-out"), Style.FadeOutSeconds, Want.FadeOut, Tolerance);
	}
	return true;
}

bool FBFResultMenuPresenceTest::RunTest(const FString& Parameters)
{
	using namespace BFResultBannerTestData;
	using namespace BFResultBannerRules;
	const FBFResultMenuTiming Timing = MakeMenuTiming();

	TestEqual(TEXT("The screen is clear when the menu opens"), GetBlackoutOpacity(Timing, 0.f), 0.f, Tolerance);
	TestEqual(TEXT("Half black half way through the blackout"), GetBlackoutOpacity(Timing, 0.5f), 0.5f, Tolerance);
	TestEqual(TEXT("Black at the end of the blackout"), GetBlackoutOpacity(Timing, 1.f), 1.f, Tolerance);
	TestEqual(TEXT("Black after the blackout"), GetBlackoutOpacity(Timing, 30.f), 1.f, Tolerance);
	TestEqual(TEXT("No blackout time: black at once"), GetBlackoutOpacity(FBFResultMenuTiming(), 0.f), 1.f, Tolerance);

	TestEqual(TEXT("No band when the menu opens"), GetPromptOpacity(Timing, 0.f), 0.f, Tolerance);
	TestEqual(TEXT("No band through the blackout"), GetPromptOpacity(Timing, 0.99f), 0.f, Tolerance);
	TestEqual(TEXT("Half the band half way through its fade-in"), GetPromptOpacity(Timing, 1.2f), 0.5f, Tolerance);
	TestEqual(TEXT("The whole band at the end of its fade-in"), GetPromptOpacity(Timing, 1.4f), 1.f, Tolerance);
	TestEqual(TEXT("The whole band after its fade-in"), GetPromptOpacity(Timing, 30.f), 1.f, Tolerance);
	TestEqual(TEXT("No fade-in: the whole band at the end of the blackout"), GetPromptOpacity(FBFResultMenuTiming{ 1.f, 0.f }, 1.f), 1.f, Tolerance);

	TestFalse(TEXT("The band has not started before the end of the blackout"), HasPromptStarted(Timing, 0.99f));
	TestTrue(TEXT("The band starts at the end of the blackout"), HasPromptStarted(Timing, 1.f));
	TestTrue(TEXT("No blackout time: the band starts at once"), HasPromptStarted(FBFResultMenuTiming(), 0.f));

	TestFalse(TEXT("No choice through the blackout"), CanChoose(Timing, 0.99f));
	TestFalse(TEXT("No choice as the band starts to show"), CanChoose(Timing, 1.f));
	TestFalse(TEXT("No choice while the band fades in"), CanChoose(Timing, 1.39f));
	TestTrue(TEXT("A choice once the band is fully shown"), CanChoose(Timing, 1.4f));
	TestTrue(TEXT("A choice after the band is fully shown"), CanChoose(Timing, 30.f));
	TestTrue(TEXT("No fade-in: a choice at the end of the blackout"), CanChoose(FBFResultMenuTiming{ 1.f, 0.f }, 1.f));
	TestTrue(TEXT("No blackout and no fade-in time: a choice at once"), CanChoose(FBFResultMenuTiming(), 0.f));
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
	ViewModel->Open(FBFResultMenuTiming());
	ViewModel->Advance(0.05f);
	TestEqual(TEXT("No blackout and no fade-in time: the band starts on the first advance"), PromptStarts, 3);
	return true;
}

#endif
