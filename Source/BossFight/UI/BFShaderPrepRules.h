#pragma once

#include "CoreMinimal.h"

namespace BFShaderPrepRules
{
	// The title holds the fight back while the engine still builds pipelines, but never longer than MaxSeconds.
	BOSSFIGHT_API bool ShouldWait(uint32 NumRemaining, double WaitedSeconds, double MaxSeconds);
	// Remaining can grow during the wait, when a map asks for more. The share never goes above 1 or below 0.
	BOSSFIGHT_API float GetDoneShare(uint32 NumAtStart, uint32 NumRemaining);
}
