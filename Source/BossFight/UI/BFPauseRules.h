#pragma once

#include "CoreMinimal.h"
#include "UI/BFResultBannerRules.h"

namespace BFPauseRules
{
	// The pause menu opens over the fight when no other menu is active, and not while the death sequence runs or the result menu waits
	// (Q-007). The victory banner may be paused. A menu that is closing is no longer active, so the menu opens again at once
	// after it closes. A pause menu opened at once waits, not yet active, until the closed one has left: it is open already then. While
	// the boss intro runs, the pause key skips it instead (Q-008).
	BOSSFIGHT_API bool CanOpen(EBFResultPhase ResultPhase, int32 ActiveMenuCount, bool bPauseMenuOpen, bool bIntroRunning);
}
