#pragma once

#include "CoreMinimal.h"

namespace BFBossProjectileRules
{
	BOSSFIGHT_API FVector StraightPosition(const FVector& Origin, const FVector& Direction, float Speed, float Age);
	// Radius after the sphere has flown Traveled of Range: StartRadius at the mouth, EndRadius at the end of the range.
	BOSSFIGHT_API float StraightRadius(float StartRadius, float EndRadius, float Range, float Traveled);
	BOSSFIGHT_API bool IsStraightSpent(float Speed, float Range, float Age);
	// Point on the arc from Start to Landing at Alpha (0 to 1). The arc rises ArcHeight above the straight line at its middle.
	BOSSFIGHT_API FVector LobPosition(const FVector& Start, const FVector& Landing, float ArcHeight, float Alpha);
	BOSSFIGHT_API bool CanHitAgain(double LastHitTime, double Now, float MinInterval);
	// How many spheres an emitter that opened at age 0 sends in (PreviousAge, Age]. The first goes out at age 0. An Interval of 0
	// sends only that first one.
	BOSSFIGHT_API int32 CountEmissions(float PreviousAge, float Age, float Interval);
	// Unit flight direction; bLevel drops the vertical part so the sphere flies level with the ground.
	BOSSFIGHT_API FVector LevelDirection(const FVector& Direction, bool bLevel);
	// Unit direction from the spawn point toward ToTarget, turned back inside a cone of MaxAngleDegrees around Forward so a shot
	// never leaves far from where the mouth points. A zero ToTarget gives Forward.
	BOSSFIGHT_API FVector AimDirection(const FVector& Forward, const FVector& ToTarget, float MaxAngleDegrees);
	// Unit direction of line Index of Count lines spread evenly over FanDegrees, the first and the last on its edges. The fan is
	// centered on Direction and opens toward the part of Side that is square to it. A single line gives Direction.
	BOSSFIGHT_API FVector FanDirection(const FVector& Direction, const FVector& Side, float FanDegrees, int32 Index, int32 Count);
}
