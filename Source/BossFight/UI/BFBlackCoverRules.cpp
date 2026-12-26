#include "UI/BFBlackCoverRules.h"

float BFBlackCoverRules::GetClosingDarkness(float FromDarkness, float CloseSeconds, double ElapsedSeconds)
{
	const float Alpha = CloseSeconds > 0.f ? FMath::Clamp(static_cast<float>(ElapsedSeconds / CloseSeconds), 0.f, 1.f) : 1.f;
	return FMath::Lerp(FromDarkness, 1.f, Alpha);
}

bool BFBlackCoverRules::CanOpenMap(float DrawnDarkness, double MinSeconds, double ElapsedSeconds)
{
	return DrawnDarkness >= 1.f && ElapsedSeconds >= MinSeconds;
}
