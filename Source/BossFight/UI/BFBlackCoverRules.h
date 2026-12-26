#pragma once

#include "CoreMinimal.h"

namespace BFBlackCoverRules
{
	BOSSFIGHT_API float GetClosingDarkness(float FromDarkness, float CloseSeconds, double ElapsedSeconds);
	// The map load stops the screen on the frame before it, so that frame has to be black. DrawnDarkness is what the last frame drew.
	BOSSFIGHT_API bool CanOpenMap(float DrawnDarkness, double MinSeconds, double ElapsedSeconds);
}
