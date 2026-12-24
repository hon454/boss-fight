#pragma once

#include "CoreMinimal.h"

// Where the blade was at one moment: hilt and tip in world space.
struct FBFSwordTrailSample
{
	FVector Hilt = FVector::ZeroVector;
	FVector Tip = FVector::ZeroVector;
	double Time = 0.0;
};

// One edge of the trail sheet. Age is how long ago the blade was there.
struct FBFSwordTrailPoint
{
	FVector Hilt = FVector::ZeroVector;
	FVector Tip = FVector::ZeroVector;
	float Age = 0.f;
};

namespace BFSwordTrailRules
{
	// The blade between two samples. Hilt and tip follow Catmull-Rom curves through the neighbouring samples, and the tip is
	// then put back at the blade length from the hilt, so a fast swing draws an arc rather than a chord.
	// Samples are oldest first; Index is the older sample of the pair, Alpha 0 at it and 1 at the next.
	BOSSFIGHT_API FBFSwordTrailPoint Interpolate(TConstArrayView<FBFSwordTrailSample> Samples, int32 Index, float Alpha, double Now);

	// The trail edges, newest first, from the newest sample back to Lifetime ago. Each gap between samples is split so the
	// blade turns at most MaxStepDegrees between edges, and neither end travels more than MaxStepDistance cm between edges when that
	// is above 0. The last edge is cut at exactly Lifetime.
	BOSSFIGHT_API TArray<FBFSwordTrailPoint> BuildPoints(TConstArrayView<FBFSwordTrailSample> Samples, double Now, float Lifetime, float MaxStepDegrees,
		float MaxStepDistance = 0.f);
}
