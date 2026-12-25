#pragma once

#include "CoreMinimal.h"

class UBFBattleMusicSettings;

enum class EBFBattleMusicCue : uint8
{
	// There is no fight, or the player leaves it.
	None,
	Play,
	PlayPaused,
	Victory,
	Death
};

struct FBFBattleMusicQuery
{
	bool bFightOn = false;
	// The title was chosen, and the fight stands until its map opens.
	bool bLeaving = false;
	bool bPlayerDead = false;
	bool bBossDefeated = false;
	bool bPaused = false;
};

namespace BFBattleMusicRules
{
	BOSSFIGHT_API EBFBattleMusicCue Decide(const FBFBattleMusicQuery& Query);
	BOSSFIGHT_API bool IsPlaying(EBFBattleMusicCue Cue);
	BOSSFIGHT_API float GetVolume(EBFBattleMusicCue Cue, const UBFBattleMusicSettings& Settings);
	// From the cue to the silence, or for a playing cue to its volume.
	BOSSFIGHT_API float GetFadeSeconds(EBFBattleMusicCue Cue, const UBFBattleMusicSettings& Settings);
}
