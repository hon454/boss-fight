#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Audio/BFMusicRules.h"
#include "Audio/BFMusicSettings.h"
#include "UI/BFMenuHUD.h"
#include "UI/BFResultSettings.h"
#include "UI/BFTitleSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMusicCueTest, "BossFight.Music.Cue",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMusicEndsInTimeTest, "BossFight.Music.EndsInTime",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFMusicCueTest::RunTest(const FString& Parameters)
{
	using namespace BFMusicRules;
	const auto Is = [this](const TCHAR* What, EBFMusicCue Expected, const FBFMusicQuery& Query) { TestTrue(What, Decide(Query) == Expected); };

	Is(TEXT("No fight, no music"), EBFMusicCue::None, {});
	Is(TEXT("No fight and paused, no music"), EBFMusicCue::None, { .bPaused = true });
	Is(TEXT("The fight plays the music"), EBFMusicCue::Play, { .bFightOn = true });
	Is(TEXT("A pause in the fight keeps it, lower"), EBFMusicCue::PlayPaused, { .bFightOn = true, .bPaused = true });
	Is(TEXT("The boss's defeat ends it"), EBFMusicCue::Victory, { .bFightOn = true, .bBossDefeated = true });
	Is(TEXT("The player's death ends it"), EBFMusicCue::Death, { .bFightOn = true, .bPlayerDead = true });
	Is(TEXT("A death after the victory ends it as a death, before that sooner banner"), EBFMusicCue::Death, { .bFightOn = true, .bPlayerDead = true, .bBossDefeated = true });
	Is(TEXT("A boss that goes back to sleep over a dead player does not cut the death's fade"), EBFMusicCue::Death, { .bPlayerDead = true });
	Is(TEXT("The way to the title ends it, from a paused fight"), EBFMusicCue::None, { .bFightOn = true, .bLeaving = true, .bPaused = true });

	Is(TEXT("The title plays its music with no fight"), EBFMusicCue::Play, { .bOnTitle = true });
	Is(TEXT("Start on the title ends it"), EBFMusicCue::None, { .bOnTitle = true, .bLeaving = true });

	UBFMusicSettings* Settings = NewObject<UBFMusicSettings>();
	Settings->Volume = 0.5f;
	Settings->PausedShare = 0.25f;
	Settings->PauseFadeSeconds = 1.f;
	Settings->VictoryFadeSeconds = 2.f;
	Settings->DeathFadeSeconds = 3.f;
	Settings->LeaveFadeSeconds = 4.f;
	const auto Sounds = [this, Settings](const TCHAR* What, EBFMusicCue Cue, bool bPlaying, float Volume, float Seconds)
	{
		TestEqual(FString::Printf(TEXT("%s: the music plays"), What), IsPlaying(Cue), bPlaying);
		TestEqual(FString::Printf(TEXT("%s: the volume"), What), GetVolume(Cue, *Settings), Volume);
		TestEqual(FString::Printf(TEXT("%s: the fade's seconds"), What), GetFadeSeconds(Cue, *Settings), Seconds);
	};
	Sounds(TEXT("The fight"), EBFMusicCue::Play, true, 0.5f, 1.f);
	Sounds(TEXT("The paused fight"), EBFMusicCue::PlayPaused, true, 0.125f, 1.f);
	Sounds(TEXT("The victory"), EBFMusicCue::Victory, false, 0.f, 2.f);
	Sounds(TEXT("The death"), EBFMusicCue::Death, false, 0.f, 3.f);
	Sounds(TEXT("No fight"), EBFMusicCue::None, false, 0.f, 4.f);
	return true;
}

// A value tuned in one of the assets can bring the music into a banner's sound (spec Q-082 AC3), the title's music or the fight's first picture
// (spec Q-084 AC2), and nothing on the screen shows it.
bool FBFMusicEndsInTimeTest::RunTest(const FString& Parameters)
{
	const UBFMusicSettings* Music = LoadObject<UBFMusicSettings>(nullptr, TEXT("/Game/_BossFight/Shared/Music/DA_BattleMusic.DA_BattleMusic"));
	const UBFMusicSettings* TitleMusic = LoadObject<UBFMusicSettings>(nullptr, TEXT("/Game/_BossFight/Shared/Music/DA_TitleMusic.DA_TitleMusic"));
	const UBFResultSettings* Results = LoadObject<UBFResultSettings>(nullptr, TEXT("/Game/_BossFight/UI/Result/DA_ResultScreen.DA_ResultScreen"));
	const UBFTitleSettings* Title = LoadObject<UBFTitleSettings>(nullptr, TEXT("/Game/_BossFight/UI/Title/DA_TitleScreen.DA_TitleScreen"));
	if (!TestNotNull(TEXT("The battle music's data asset loads"), Music) || !TestNotNull(TEXT("The title music's data asset loads"), TitleMusic)
		|| !TestNotNull(TEXT("The result screen's data asset loads"), Results) || !TestNotNull(TEXT("The title screen's data asset loads"), Title))
	{
		return false;
	}
	// The audio device ends a fade up to a few long frames late.
	constexpr float Margin = 0.1f;
	const auto IsBefore = [this](const TCHAR* What, float Fade, float Delay)
	{
		TestTrue(FString::Printf(TEXT("%s: the music is gone (%.2f s) before the banner's sound (%.2f s)"), What, Fade, Delay), Fade + Margin <= Delay);
	};
	IsBefore(TEXT("Death"), BFMusicRules::GetFadeSeconds(EBFMusicCue::Death, *Music), Results->DeathBanner.DelaySeconds);
	IsBefore(TEXT("Victory"), BFMusicRules::GetFadeSeconds(EBFMusicCue::Victory, *Music), Results->VictoryBanner.DelaySeconds);
	const float Death = BFMusicRules::GetFadeSeconds(EBFMusicCue::Death, *Music);
	const float Victory = BFMusicRules::GetFadeSeconds(EBFMusicCue::Victory, *Music);
	TestTrue(FString::Printf(TEXT("A death in the victory's fade (%.2f s) can only shorten it (%.2f s)"), Victory, Death), Death <= Victory);
	const float Leave = BFMusicRules::GetFadeSeconds(EBFMusicCue::None, *Music);
	const auto SecondsToMap = [](float ClosingSeconds) { return FMath::Max(ClosingSeconds, static_cast<float>(ABFMenuHUD::OpenMapDelaySeconds)); };
	const float TitleLoads = SecondsToMap(Results->ClosingFadeSeconds);
	TestTrue(FString::Printf(TEXT("The fade on the way to the title (%.3f s) is over before the title's map, with its own music, loads (%.3f s)"), Leave, TitleLoads), Leave <= TitleLoads);
	TestTrue(FString::Printf(TEXT("The same fade at a restart (%.3f s) is over before the black clears (%.3f s)"), Leave, Results->OpeningBlackSeconds), Leave <= Results->OpeningBlackSeconds);

	// In a recording a fade of 0.30 s was silent 0.32 s after Start.
	constexpr float TitleMargin = 0.05f;
	// The shortest load of the Arena measured, in the editor with its assets in memory. A packaged game took 0.18 s and more.
	constexpr float ShortestLoad = 0.1f;
	const float LeaveTitle = BFMusicRules::GetFadeSeconds(EBFMusicCue::None, *TitleMusic);
	const float FightShows = SecondsToMap(Title->ClosingFadeSeconds) + ShortestLoad + Results->OpeningBlackSeconds;
	TestTrue(FString::Printf(TEXT("The title music's fade after Start (%.3f s) is over before the fight shows (%.3f s)"), LeaveTitle, FightShows),
		LeaveTitle + TitleMargin <= FightShows + UE_KINDA_SMALL_NUMBER);
	return true;
}

#endif
