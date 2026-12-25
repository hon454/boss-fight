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

FBFResultMenuTiming UBFResultSettings::GetMenuTiming() const
{
	FBFResultMenuTiming Timing;
	Timing.BlackoutSeconds = BlackoutSeconds;
	Timing.PromptFadeInSeconds = PromptFadeInSeconds;
	return Timing;
}

FBFResultBannerTiming UBFResultSettings::GetOpeningTiming() const
{
	FBFResultBannerTiming Timing;
	Timing.HoldSeconds = OpeningBlackSeconds;
	Timing.FadeOutSeconds = OpeningFadeSeconds;
	return Timing;
}
