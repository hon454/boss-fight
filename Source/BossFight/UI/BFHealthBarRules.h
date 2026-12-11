#pragma once

#include "CoreMinimal.h"

struct FBFDelayedFill
{
	float Percent = 1.f;
	float HoldSecondsLeft = 0.f;
};

namespace BFHealthBarRules
{
	BOSSFIGHT_API float GetFillPercent(float Current, float Max);
	BOSSFIGHT_API float GetBarLength(float Max, float LengthPerPoint, float MaxLength);
	BOSSFIGHT_API float AdvanceDisplayedFill(float Displayed, float Target, float DeltaSeconds, float RiseSmoothingSeconds);
	BOSSFIGHT_API FBFDelayedFill OnFillChanged(const FBFDelayedFill& Delayed, float OldFill, float NewFill, float HoldSeconds, bool bContinuousDrain = false);
	BOSSFIGHT_API FBFDelayedFill Advance(const FBFDelayedFill& Delayed, float Fill, float DeltaSeconds, float DrainPerSecond);
}
