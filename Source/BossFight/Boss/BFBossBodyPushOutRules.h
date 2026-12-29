#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectKey.h"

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

// A stretch of an animation in which the bodies on Bones do not push. It outlives its closing while one of them is over the player.
struct FBFNoPushWindow
{
	FObjectKey Source;
	TArray<FName> Bones;

	// The serial of the boss's last hit window when this one closed (UBFHitSweepComponent::GetHitWindowSerial). Unset while it is open.
	TOptional<int32> ClosedAtHitWindow;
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

namespace BFBossBodyPushOutRules
{
	// How far the capsule's surface reaches into the body. Zero when they are apart.
	BOSSFIGHT_API float PenetrationDepth(const FBFPushBody& Body, const FBFPushCapsule& Capsule);

	// The overlapping body that decides where the capsule goes: the fastest one past MinMotion, or the deepest one when all are slower.
	BOSSFIGHT_API const FBFPushBody* FindPushingBody(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, float MinMotion);

	// Whether the bodies of the window still do not push. A closed window ends when the player is clear of them or a hit window opens after it closed.
	BOSSFIGHT_API bool KeepsNoPushWindow(const FBFNoPushWindow& Window, TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, int32 HitWindowSerial);

	BOSSFIGHT_API bool IsInNoPushWindow(const FBFPushBody& Body, TConstArrayView<FBFNoPushWindow> Windows);

	// The horizontal move that takes back what the character walked further into the bodies he overlaps (ADR 0039). It is never longer than Walked.
	BOSSFIGHT_API FVector TakeBackWalkInto(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, const FVector& Walked);

	// Horizontal move, away from the nearest point of the body's axis, that leaves Separation between the two surfaces.
	BOSSFIGHT_API FVector HorizontalPush(const FBFPushBody& Body, const FBFPushCapsule& Capsule, float Separation);

	// Horizontal move that clears every body, taking the deepest one first. MaxIterations bounds bodies that push against each other.
	BOSSFIGHT_API FVector ResolvePush(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, float Separation, int32 MaxIterations);

	// Horizontal move that lets the fastest overlapping body go past: to its left, to its right or behind it, never ahead of it.
	// HeldExit is the way chosen earlier in the same contact. It changes only from a side to behind, so the player does not shake.
	BOSSFIGHT_API FVector ResolvePushAroundMotion(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, const FBFPushAroundParams& Params, EBFPushExit& HeldExit);

	// Which body is the fastest, and whether it is past MinMotion, changes from frame to frame. Without this the push would turn
	// back each time and shake the player (ADR 0038). HeldDirection is the direction of the contact so far.
	BOSSFIGHT_API FVector KeepPushFromTurningBack(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, const FBFPushAroundParams& Params, const FVector& Push, FVector& HeldDirection);

	// MaxSpeed of zero or less means no limit.
	BOSSFIGHT_API FVector LimitPush(const FVector& Push, float MaxSpeed, float DeltaSeconds);
}
