#pragma once

#include "Curves/RichCurve.h"
#include "Math/Interval.h"

// Shares out the turn toward the target over the stretch of a montage that an attack tracks in. Whatever the curve holds, its mean over the
// montage seconds that are really played is 1, so the boss turns at most the tracking rate times that stretch.
class BOSSFIGHT_API FBFBossTurnCurve
{
public:
	FBFBossTurnCurve() = default;
	// Curve is over montage seconds. Skipped is what a jump of the montage leaves out; an empty interval leaves out nothing.
	FBFBossTurnCurve(const FRichCurve& InCurve, float Start, float Lock, const FFloatInterval& Skipped);

	// False without keys, or with nothing under them. The turn then runs at the constant rate.
	bool IsSet() const { return PlayedArea > 0.f; }
	// The part of the tracking rate for the frame that plays the next Step montage seconds from Position on. After the lock there is none.
	float GetScale(float Position, float Step) const;

private:
	float AreaFrom(float Position, float Step) const;

	FRichCurve Curve;
	TArray<FFloatInterval, TInlineAllocator<2>> Played;
	float PlayedSeconds = 0.f;
	float PlayedArea = 0.f;
};
