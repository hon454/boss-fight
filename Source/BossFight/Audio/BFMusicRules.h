#pragma once

#include "CoreMinimal.h"

class UBFMusicSettings;

enum class EBFMusicCue : uint8
{
	// Neither the title nor a fight is on, or the player leaves it.
	None,
	Play,
	PlayPaused,
	Victory,
	Death
};

struct FBFMusicQuery
{
	bool bOnTitle = false;
	bool bFightOn = false;
	// Another map was chosen, and this one stands until that opens.
	bool bLeaving = false;
	bool bPlayerDead = false;
	bool bBossDefeated = false;
	bool bPaused = false;
};

namespace BFMusicRules
{
	BOSSFIGHT_API EBFMusicCue Decide(const FBFMusicQuery& Query);
	BOSSFIGHT_API bool IsPlaying(EBFMusicCue Cue);
	BOSSFIGHT_API float GetVolume(EBFMusicCue Cue, const UBFMusicSettings& Settings);
	// From the cue to the silence, or for a playing cue to its volume.
	BOSSFIGHT_API float GetFadeSeconds(EBFMusicCue Cue, const UBFMusicSettings& Settings);
}
