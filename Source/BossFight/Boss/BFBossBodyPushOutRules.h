#pragma once

#include "CoreMinimal.h"

// A dragon body capsule in world space. Start and End are the centres of the two caps.
struct FBFPushBody
{
	FVector Start = FVector::ZeroVector;
	FVector End = FVector::ZeroVector;
	float Radius = 0.f;
	FName BoneName;

	// How far the two ends moved since the previous frame.
	FVector StartMotion = FVector::ZeroVector;
	FVector EndMotion = FVector::ZeroVector;
};

// An upright character capsule. HalfSegment is the half height without the cap.
struct FBFPushCapsule
{
	FVector Center = FVector::ZeroVector;
	float Radius = 0.f;
	float HalfSegment = 0.f;
};

// The way out of a moving body, seen along its motion.
enum class EBFPushExit : uint8
{
	None,
	Left,
	Right,
	Behind
};

struct FBFPushAroundParams
{
	float Separation = 0.f;
	int32 MaxIterations = 0;

	// A body that moved less than this in the frame pushes away from itself.
	float MinMotion = 0.f;

	// When every way around is longer than this, the body pushes away from itself.
	float MaxDetour = 0.f;
};

struct FBFPushEarlyParams
{
	float LookAheadSeconds = 0.f;

	// Multiplies the speed that would leave the body's path just as the body arrives.
	float Strength = 0.f;
	float MaxSpeed = 0.f;

	// A body slower than this is not stepped away from.
	float MinBodySpeed = 0.f;

	// A longer way to the side is left to the push at contact.
	float MaxDistance = 0.f;
	float Separation = 0.f;
};

namespace BFBossBodyPushOutRules
{
	// How far the capsule's surface reaches into the body. Zero when they are apart.
	BOSSFIGHT_API float PenetrationDepth(const FBFPushBody& Body, const FBFPushCapsule& Capsule);

	// Horizontal move, away from the nearest point of the body's axis, that leaves Separation between the two surfaces.
	BOSSFIGHT_API FVector HorizontalPush(const FBFPushBody& Body, const FBFPushCapsule& Capsule, float Separation);

	// Horizontal move that clears every body, taking the deepest one first. MaxIterations bounds bodies that push against each other.
	BOSSFIGHT_API FVector ResolvePush(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, float Separation, int32 MaxIterations);

	// Horizontal move that lets the fastest overlapping body go past: to its left, to its right or behind it, never ahead of it.
	// HeldExit is the way chosen earlier in the same contact. It changes only from a side to behind, so the player does not shake.
	BOSSFIGHT_API FVector ResolvePushAroundMotion(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, const FBFPushAroundParams& Params, EBFPushExit& HeldExit);

	// Velocity that starts to take the capsule to the side of the path of the body that arrives first, if its motion goes on.
	// It is weak at the end of the look-ahead and grows as the body comes near.
	BOSSFIGHT_API FVector EarlyPushVelocity(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, const FBFPushEarlyParams& Params, float DeltaSeconds, EBFPushExit& HeldExit);

	// MaxSpeed of zero or less means no limit.
	BOSSFIGHT_API FVector LimitPush(const FVector& Push, float MaxSpeed, float DeltaSeconds);
}
