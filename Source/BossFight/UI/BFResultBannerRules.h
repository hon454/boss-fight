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

// Seconds from the opening of the result menu: the screen darkens to black, then the prompt band fades in.
struct FBFResultMenuTiming
{
	float BlackoutSeconds = 0.f;
	float PromptFadeInSeconds = 0.f;
};

// Which result the screen shows: nothing, a banner, or the result menu after that banner.
enum class EBFResultPhase : uint8
{
	None,
	Death,
	DeathMenu,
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

	// The boss's death starts the victory unless the player is dead or the death's banner or menu is up: when both die, the death wins.
	BOSSFIGHT_API bool ShouldStartVictory(EBFResultPhase Phase, bool bPlayerDead);
	// The player's death always starts the death banner. It covers the victory banner and closes the result menu.
	BOSSFIGHT_API EBFResultPhase GetPhaseAfterPlayerDeath(EBFResultPhase Phase);
	// The result menu opens once, from either banner, when the menu is due (spec Q-025 AC1).
	BOSSFIGHT_API bool ShouldOpenMenu(EBFResultPhase Phase, const FBFResultBannerTiming& Timing, float MenuDelaySeconds, float ElapsedSeconds);
	BOSSFIGHT_API EBFResultPhase GetMenuPhase(EBFResultPhase BannerPhase);

	BOSSFIGHT_API float GetBlackoutOpacity(const FBFResultMenuTiming& Timing, float ElapsedSeconds);
	BOSSFIGHT_API float GetPromptOpacity(const FBFResultMenuTiming& Timing, float ElapsedSeconds);
	BOSSFIGHT_API bool HasPromptStarted(const FBFResultMenuTiming& Timing, float ElapsedSeconds);
	// The menu takes input once the blackout is complete and the prompt band has fully faded in.
	BOSSFIGHT_API bool CanChoose(const FBFResultMenuTiming& Timing, float ElapsedSeconds);
}
