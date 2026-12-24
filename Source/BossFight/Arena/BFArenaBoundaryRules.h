#pragma once

#include "Containers/Array.h"
#include "Math/Transform.h"
#include "Math/Vector.h"

namespace BFArenaBoundaryRules
{
	// Horizontal only. False for a zero direction, a negative distance, or a margin that leaves no room.
	BOSSFIGHT_API bool CanReach(const FVector& Center, float Radius, float BodyMargin, const FVector& Start, const FVector& Direction, float Distance);

	// How far a move from Start in Direction can go before it leaves the circle for good. Zero for a move that never comes inside, a zero
	// direction, or a margin that leaves no room. Horizontal only.
	BOSSFIGHT_API float GetRoom(const FVector& Center, float Radius, float Margin, const FVector& Start, const FVector& Direction);

	// A ring is a polygon whose corners lie on the circle, so its inner faces never leave the circle.
	BOSSFIGHT_API float GetRingInnerDistance(float Radius, int32 Segments);

	// One transform per segment for a 100 cm cube, relative to the boundary's centre at floor height. Neighbours overlap outside the circle.
	BOSSFIGHT_API TArray<FTransform> MakeRingBlocks(float Radius, float Height, float Thickness, int32 Segments);
}
