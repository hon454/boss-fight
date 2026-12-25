#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Audio/BFBattleMusicRules.h"
#include "Audio/BFBattleMusicSettings.h"
#include "UI/BFMenuHUD.h"
#include "UI/BFResultSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBattleMusicCueTest, "BossFight.Music.Cue",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBattleMusicEndsInTimeTest, "BossFight.Music.EndsInTime",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBattleMusicCueTest::RunTest(const FString& Parameters)
{
	using namespace BFBattleMusicRules;
	const auto Is = [this](const TCHAR* What, EBFBattleMusicCue Expected, const FBFBattleMusicQuery& Query) { TestTrue(What, Decide(Query) == Expected); };

	Is(TEXT("No fight, no music"), EBFBattleMusicCue::None, {});
	Is(TEXT("No fight and paused, no music"), EBFBattleMusicCue::None, { .bPaused = true });
	Is(TEXT("The fight plays the music"), EBFBattleMusicCue::Play, { .bFightOn = true });
	Is(TEXT("A pause in the fight keeps it, lower"), EBFBattleMusicCue::PlayPaused, { .bFightOn = true, .bPaused = true });
	Is(TEXT("The boss's defeat ends it"), EBFBattleMusicCue::Victory, { .bFightOn = true, .bBossDefeated = true });
	Is(TEXT("The player's death ends it"), EBFBattleMusicCue::Death, { .bFightOn = true, .bPlayerDead = true });
	Is(TEXT("A death after the victory ends it as a death, before that sooner banner"), EBFBattleMusicCue::Death, { .bFightOn = true, .bPlayerDead = true, .bBossDefeated = true });
	Is(TEXT("A boss that goes back to sleep over a dead player does not cut the death's fade"), EBFBattleMusicCue::Death, { .bPlayerDead = true });
	Is(TEXT("The way to the title ends it, from a paused fight"), EBFBattleMusicCue::None, { .bFightOn = true, .bLeaving = true, .bPaused = true });

	UBFBattleMusicSettings* Settings = NewObject<UBFBattleMusicSettings>();
	Settings->Volume = 0.5f;
	Settings->PausedShare = 0.25f;
	Settings->PauseFadeSeconds = 1.f;
	Settings->VictoryFadeSeconds = 2.f;
	Settings->DeathFadeSeconds = 3.f;
	Settings->LeaveFadeSeconds = 4.f;
	const auto Sounds = [this, Settings](const TCHAR* What, EBFBattleMusicCue Cue, bool bPlaying, float Volume, float Seconds)
	{
		TestEqual(FString::Printf(TEXT("%s: the music plays"), What), IsPlaying(Cue), bPlaying);
		TestEqual(FString::Printf(TEXT("%s: the volume"), What), GetVolume(Cue, *Settings), Volume);
		TestEqual(FString::Printf(TEXT("%s: the fade's seconds"), What), GetFadeSeconds(Cue, *Settings), Seconds);
	};
	Sounds(TEXT("The fight"), EBFBattleMusicCue::Play, true, 0.5f, 1.f);
	Sounds(TEXT("The paused fight"), EBFBattleMusicCue::PlayPaused, true, 0.125f, 1.f);
	Sounds(TEXT("The victory"), EBFBattleMusicCue::Victory, false, 0.f, 2.f);
	Sounds(TEXT("The death"), EBFBattleMusicCue::Death, false, 0.f, 3.f);
	Sounds(TEXT("No fight"), EBFBattleMusicCue::None, false, 0.f, 4.f);
	return true;
}

// A value tuned in either asset can bring the music into a banner's sound or have the title's map cut its fade (spec Q-082 AC3), and nothing on
// the screen shows it.
bool FBFBattleMusicEndsInTimeTest::RunTest(const FString& Parameters)
{
	const UBFBattleMusicSettings* Music = LoadObject<UBFBattleMusicSettings>(nullptr, TEXT("/Game/_BossFight/Shared/Music/DA_BattleMusic.DA_BattleMusic"));
	const UBFResultSettings* Results = LoadObject<UBFResultSettings>(nullptr, TEXT("/Game/_BossFight/UI/Result/DA_ResultScreen.DA_ResultScreen"));
	if (!TestNotNull(TEXT("The battle music's data asset loads"), Music) || !TestNotNull(TEXT("The result screen's data asset loads"), Results))
	{
		return false;
	}
	// The audio device ends a fade up to a few long frames late.
	constexpr float Margin = 0.1f;
	const auto IsBefore = [this](const TCHAR* What, float Fade, float Delay)
	{
		TestTrue(FString::Printf(TEXT("%s: the music is gone (%.2f s) before the banner's sound (%.2f s)"), What, Fade, Delay), Fade + Margin <= Delay);
	};
	IsBefore(TEXT("Death"), BFBattleMusicRules::GetFadeSeconds(EBFBattleMusicCue::Death, *Music), Results->DeathBanner.DelaySeconds);
	IsBefore(TEXT("Victory"), BFBattleMusicRules::GetFadeSeconds(EBFBattleMusicCue::Victory, *Music), Results->VictoryBanner.DelaySeconds);
	const float Leave = BFBattleMusicRules::GetFadeSeconds(EBFBattleMusicCue::None, *Music);
	TestTrue(FString::Printf(TEXT("The fade on the way to the title (%.3f s) is over before the title's map opens (%.3f s)"), Leave, ABFMenuHUD::OpenMapDelaySeconds),
		Leave <= static_cast<float>(ABFMenuHUD::OpenMapDelaySeconds));
	return true;
}

#endif
