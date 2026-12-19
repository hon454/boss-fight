#include "UI/BFResultSettings.h"

FBFResultBannerTiming FBFResultBannerStyle::GetTiming() const
{
	FBFResultBannerTiming Timing;
	Timing.DelaySeconds = DelaySeconds;
	Timing.FadeInSeconds = FadeInSeconds;
	Timing.HoldSeconds = HoldSeconds;
	Timing.FadeOutSeconds = FadeOutSeconds;
	return Timing;
}
