#pragma once

#include "CoreMinimal.h"

// Seconds from the moment the result happens: the banner waits, fades in, holds and fades out.
struct FBFResultBannerTiming
{
	float DelaySeconds = 0.f;
	float FadeInSeconds = 0.f;
	float HoldSeconds = 0.f;
	float FadeOutSeconds = 0.f;
};

// Which result the screen shows: nothing, the death banner, the victory banner, or the result menu after the victory banner.
enum class EBFResultPhase : uint8
{
	None,
	Death,
	Victory,
	VictoryMenu
};

namespace BFResultBannerRules
{
	BOSSFIGHT_API float GetTotalSeconds(const FBFResultBannerTiming& Timing);
	BOSSFIGHT_API float GetOpacity(const FBFResultBannerTiming& Timing, float ElapsedSeconds);
	// The text grows from StartScale to EndScale between the start of the fade-in and the end of the fade-out.
	BOSSFIGHT_API float GetTextScale(const FBFResultBannerTiming& Timing, float StartScale, float EndScale, float ElapsedSeconds);
	BOSSFIGHT_API bool IsFinished(const FBFResultBannerTiming& Timing, float ElapsedSeconds);
	BOSSFIGHT_API bool IsMenuDue(const FBFResultBannerTiming& Timing, float MenuDelaySeconds, float ElapsedSeconds);

	// The boss's death starts the victory unless the player is dead or the death banner runs: when both die, the death wins.
	BOSSFIGHT_API bool ShouldStartVictory(EBFResultPhase Phase, bool bPlayerDead);
	// The player's death always starts the death banner. It covers the victory banner and closes the result menu.
	BOSSFIGHT_API EBFResultPhase GetPhaseAfterPlayerDeath(EBFResultPhase Phase);
	// The result menu opens once, from the victory banner, when the menu is due.
	BOSSFIGHT_API bool ShouldOpenMenu(EBFResultPhase Phase, const FBFResultBannerTiming& Timing, float MenuDelaySeconds, float ElapsedSeconds);
}
