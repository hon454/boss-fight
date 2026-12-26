#pragma once

#include "Containers/Array.h"
#include "Math/Transform.h"
#include "Math/Vector.h"

// A walk of the boss that keeps clear of a target.
struct FBFWalkQuery
{
	FVector Start = FVector::ZeroVector;
	FVector Facing = FVector::ForwardVector;
	FVector Target = FVector::ZeroVector;
	float Distance = 0.f;
	// How far the boss's head is ahead of its root. The way that has to pass the target ends there.
	float HeadReach = 0.f;
	float SideDistance = 0.f;
	float MaxAngle = 0.f;
	float WideMaxAngle = 0.f;
};

namespace BFArenaBoundaryRules
{
	// Horizontal only. False for a zero direction, a negative distance, or a margin that leaves no room.
	BOSSFIGHT_API bool CanReach(const FVector& Center, float Radius, float BodyMargin, const FVector& Start, const FVector& Direction, float Distance);

	// How far a move from Start in Direction can go before it leaves the circle for good. Zero for a move that never comes inside, a zero
	// direction, or a margin that leaves no room. Horizontal only.
	BOSSFIGHT_API float GetRoom(const FVector& Center, float Radius, float Margin, const FVector& Start, const FVector& Direction);

	// How close to Point the way from Start gets. Horizontal only.
	BOSSFIGHT_API float GetSideDistance(const FVector& Start, const FVector& Direction, float Length, const FVector& Point);

	// The direction of the walk. When no way at most MaxAngle to a side of the facing has room for the walk, straight to the centre. Else, of the
	// ways that have room and pass the target at SideDistance, the one with the most room: those at most MaxAngle to a side come first, then those
	// up to WideMaxAngle. When none passes the target so far away, the one that passes it farthest. Room as in GetRoom.
	BOSSFIGHT_API FVector FindWalkDirection(const FVector& Center, float Radius, float Margin, const FBFWalkQuery& Query);

	// A ring is a polygon whose corners lie on the circle, so its inner faces never leave the circle.
	BOSSFIGHT_API float GetRingInnerDistance(float Radius, int32 Segments);

	// One transform per segment for a 100 cm cube, relative to the boundary's centre at floor height. Neighbours overlap outside the circle.
	BOSSFIGHT_API TArray<FTransform> MakeRingBlocks(float Radius, float Height, float Thickness, int32 Segments);
}
