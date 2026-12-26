#pragma once

#include "Boss/BFBossVoiceSettings.h"

enum class EBFBossIdleVoiceChange : uint8
{
	None,
	Start,
	Stop
};

// Where the voice between attacks stands. Voices are indices into the settings' IdleVoices.
struct FBFBossIdleVoiceState
{
	// The one that sounds, or INDEX_NONE.
	int32 Sounding = INDEX_NONE;
	int32 Last = INDEX_NONE;
	// Until the sounding one ends, or until the next one may start.
	float SecondsLeft = 0.f;
	float FreeSeconds = 0.f;
};

namespace BFBossVoiceRules
{
	// Whether a voice that starts takes the turn of the one that sounds. Of two equal ones the new one sounds.
	BOSSFIGHT_API bool Interrupts(EBFBossVoice Starting, EBFBossVoice Sounding);

	// The state at the start: the first voice waits for a gap too.
	BOSSFIGHT_API FBFBossIdleVoiceState Begin(const UBFBossVoiceSettings& Settings, FRandomStream& Random);

	// Moves the voice on by the time. bFree says that the boss neither attacks nor does anything else that keeps it from an idle voice.
	// Start and Stop are about State.Sounding and the one that sounded before.
	BOSSFIGHT_API EBFBossIdleVoiceChange Advance(FBFBossIdleVoiceState& State, const UBFBossVoiceSettings& Settings, bool bFree, float DeltaSeconds, FRandomStream& Random);

	// Roll is from 0 to 1. INDEX_NONE when only the last one could be chosen.
	BOSSFIGHT_API int32 ChooseIdleVoice(TConstArrayView<FBFBossIdleVoice> Voices, int32 Last, float Roll);
}
