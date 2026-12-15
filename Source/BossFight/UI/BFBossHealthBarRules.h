#pragma once

#include "CoreMinimal.h"

namespace BFBossHealthBarRules
{
	// The bar shows from the time the boss leaves its dormant state. After the boss dies it stays until the delayed fill has caught the fill.
	BOSSFIGHT_API bool ShouldShow(bool bEngaged, bool bDead, float Fill, float DelayedFill);
	// The delayed fill lies under the whole fill. It is drawn only while it is longer than the fill, so a fading bar does not show it through the fill.
	BOSSFIGHT_API bool IsDelayedFillVisible(float Fill, float DelayedFill);
	BOSSFIGHT_API float AdvanceOpacity(float Opacity, bool bShow, float DeltaSeconds, float FadeSeconds);
}
