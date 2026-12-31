#include "UI/BFShaderPrepRules.h"

bool BFShaderPrepRules::ShouldWait(uint32 NumRemaining, double WaitedSeconds, double MaxSeconds)
{
	return NumRemaining > 0 && WaitedSeconds < MaxSeconds;
}

float BFShaderPrepRules::GetDoneShare(uint32 NumAtStart, uint32 NumRemaining)
{
	return NumAtStart > 0 ? FMath::Clamp(1.f - static_cast<float>(NumRemaining) / static_cast<float>(NumAtStart), 0.f, 1.f) : 1.f;
}
