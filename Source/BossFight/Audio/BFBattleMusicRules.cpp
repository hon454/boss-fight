#include "Audio/BFBattleMusicRules.h"

#include "Audio/BFBattleMusicSettings.h"

EBFBattleMusicCue BFBattleMusicRules::Decide(const FBFBattleMusicQuery& Query)
{
	if (Query.bLeaving)
	{
		return EBFBattleMusicCue::None;
	}
	if (Query.bPlayerDead)
	{
		return EBFBattleMusicCue::Death;
	}
	if (Query.bBossDefeated)
	{
		return EBFBattleMusicCue::Victory;
	}
	if (!Query.bFightOn)
	{
		return EBFBattleMusicCue::None;
	}
	return Query.bPaused ? EBFBattleMusicCue::PlayPaused : EBFBattleMusicCue::Play;
}

bool BFBattleMusicRules::IsPlaying(EBFBattleMusicCue Cue)
{
	return Cue == EBFBattleMusicCue::Play || Cue == EBFBattleMusicCue::PlayPaused;
}

float BFBattleMusicRules::GetVolume(EBFBattleMusicCue Cue, const UBFBattleMusicSettings& Settings)
{
	if (!IsPlaying(Cue))
	{
		return 0.f;
	}
	return Cue == EBFBattleMusicCue::PlayPaused ? Settings.Volume * Settings.PausedShare : Settings.Volume;
}

float BFBattleMusicRules::GetFadeSeconds(EBFBattleMusicCue Cue, const UBFBattleMusicSettings& Settings)
{
	switch (Cue)
	{
	case EBFBattleMusicCue::None:
		return Settings.LeaveFadeSeconds;
	case EBFBattleMusicCue::Play:
	case EBFBattleMusicCue::PlayPaused:
		return Settings.PauseFadeSeconds;
	case EBFBattleMusicCue::Victory:
		return Settings.VictoryFadeSeconds;
	case EBFBattleMusicCue::Death:
		return Settings.DeathFadeSeconds;
	}
	checkNoEntry();
	return 0.f;
}
