#pragma once

#include "CoreMinimal.h"

namespace BFFloorMarkRules
{
	// The part of a level floor that a cone of fire touches, as distances over the floor from under its tip. The tip is Height above the floor and the
	// axis looks PitchDownDegrees down. Unset when the fire does not come down within Reach.
	BOSSFIGHT_API TOptional<FFloatInterval> FindTouchedFloor(float Height, float PitchDownDegrees, float SpreadDegrees, float Reach);

	// The middles of the marks that cover the part from its near end on, Spacing apart. The first one is always there.
	BOSSFIGHT_API TArray<float> PlaceAlong(const FFloatInterval& Touched, float HalfLength, float Spacing);

	// Height is over the floor, of the place where a cue happened.
	BOSSFIGHT_API bool LeavesSpot(double Height, double MaxHeight);

	// Rise is how far a paw is above the place where it landed.
	BOSSFIGHT_API bool IsPawOnFloor(double Rise, double LiftHeight);

	// A slide ends when the paw leaves the floor, or when it has moved less than StillSpeed does in Seconds.
	BOSSFIGHT_API bool HasSlideEnded(double Rise, double LiftHeight, double Moved, double StillSpeed, double Seconds);

	// The half length of the mark along the way that a paw slid. Unset when the way is too short for a mark.
	BOSSFIGHT_API TOptional<float> FindSlideHalfLength(double Way, float MinWay, float MinHalfLength, float MaxHalfLength);

	BOSSFIGHT_API bool IsFree(TConstArrayView<FVector2D> Taken, const FVector2D& Place, float Spacing);
}
