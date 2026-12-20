#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "UI/BFResultBannerRules.h"
#include "UI/BFResultBannerViewModel.h"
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

	// The boss's death starts the victory only while the player lives and no death banner runs.
	TestTrue(TEXT("Victory from no result with the player alive"), ShouldStartVictory(EBFResultPhase::None, false));
	TestFalse(TEXT("No victory when the player is dead"), ShouldStartVictory(EBFResultPhase::None, true));
	TestFalse(TEXT("No victory while the death banner runs"), ShouldStartVictory(EBFResultPhase::Death, false));
	TestFalse(TEXT("No victory while the death banner runs and the player is dead"), ShouldStartVictory(EBFResultPhase::Death, true));

	// The player's death wins over every phase: it covers the victory banner and replaces the result menu.
	TestTrue(TEXT("Death from no result"), GetPhaseAfterPlayerDeath(EBFResultPhase::None) == EBFResultPhase::Death);
	TestTrue(TEXT("Death covers the victory banner"), GetPhaseAfterPlayerDeath(EBFResultPhase::Victory) == EBFResultPhase::Death);
	TestTrue(TEXT("Death replaces the result menu"), GetPhaseAfterPlayerDeath(EBFResultPhase::VictoryMenu) == EBFResultPhase::Death);
	TestTrue(TEXT("Death stays death"), GetPhaseAfterPlayerDeath(EBFResultPhase::Death) == EBFResultPhase::Death);

	// The menu opens once, from the victory banner, and only when it is due.
	TestFalse(TEXT("No menu before it is due"), ShouldOpenMenu(EBFResultPhase::Victory, Timing, MenuDelay, MenuDue - 0.01f));
	TestTrue(TEXT("The menu opens from the victory banner when due"), ShouldOpenMenu(EBFResultPhase::Victory, Timing, MenuDelay, MenuDue));
	TestFalse(TEXT("No second menu once it is open"), ShouldOpenMenu(EBFResultPhase::VictoryMenu, Timing, MenuDelay, MenuDue + 1.f));
	TestFalse(TEXT("No menu after the death banner"), ShouldOpenMenu(EBFResultPhase::Death, Timing, MenuDelay, MenuDue + 1.f));
	TestFalse(TEXT("No menu without a result"), ShouldOpenMenu(EBFResultPhase::None, Timing, MenuDelay, MenuDue + 1.f));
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

	// Spec Q-015 AC4: the banners are candidate B, which the user chose on 2026-12-21 (docs/game-rules.md "승리").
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
		{ TEXT("Victory"), &Settings->VictoryBanner, 72.f, FColor(230, 200, 100), 1.f, 1.08f, 1.f, 0.5f, 3.f, 0.6f },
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

#endif
