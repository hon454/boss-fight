#include "Audio/BFMusicRules.h"

#include "Audio/BFMusicSettings.h"

EBFMusicCue BFMusicRules::Decide(const FBFMusicQuery& Query)
{
	if (Query.bLeaving)
	{
		return EBFMusicCue::None;
	}
	if (Query.bPlayerDead)
	{
		return EBFMusicCue::Death;
	}
	if (Query.bBossDefeated)
	{
		return EBFMusicCue::Victory;
	}
	if (!Query.bFightOn && !Query.bOnTitle)
	{
		return EBFMusicCue::None;
	}
	return Query.bPaused ? EBFMusicCue::PlayPaused : EBFMusicCue::Play;
}

bool BFMusicRules::IsPlaying(EBFMusicCue Cue)
{
	return Cue == EBFMusicCue::Play || Cue == EBFMusicCue::PlayPaused;
}

float BFMusicRules::GetVolume(EBFMusicCue Cue, const UBFMusicSettings& Settings)
{
	if (!IsPlaying(Cue))
	{
		return 0.f;
	}
	return Cue == EBFMusicCue::PlayPaused ? Settings.Volume * Settings.PausedShare : Settings.Volume;
}

float BFMusicRules::GetFadeSeconds(EBFMusicCue Cue, const UBFMusicSettings& Settings)
{
	switch (Cue)
	{
	case EBFMusicCue::None:
		return Settings.LeaveFadeSeconds;
	case EBFMusicCue::Play:
	case EBFMusicCue::PlayPaused:
		return Settings.PauseFadeSeconds;
	case EBFMusicCue::Victory:
		return Settings.VictoryFadeSeconds;
	case EBFMusicCue::Death:
		return Settings.DeathFadeSeconds;
	}
	checkNoEntry();
	return 0.f;
}
