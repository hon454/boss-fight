#include "UI/BFPauseRules.h"

bool BFPauseRules::CanOpen(EBFResultPhase ResultPhase, int32 ActiveMenuCount, bool bPauseMenuOpen, bool bIntroRunning)
{
	return !bIntroRunning && !bPauseMenuOpen && ActiveMenuCount == 0 && (ResultPhase == EBFResultPhase::None || ResultPhase == EBFResultPhase::Victory);
}
