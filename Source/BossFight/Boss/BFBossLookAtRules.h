#pragma once

#include "CoreMinimal.h"

enum class EBFBossLookAtAim : uint8;
struct FBFBossLookAtLimits;
struct FBFBossLookAtNearest;

struct FBFBossLookAtAngles
{
	float Yaw = 0.f;
	float Pitch = 0.f;
};

// What turns the head now. An earlier one in the list wins over a later one, except None.
enum class EBFBossLookAtSource : uint8
{
	None,
	// The look-at cheat.
	Forced,
	// An attack's look-at window.
	Window,
	// The boss watches the target: between attacks, and in an attack after its follow-through.
	Watch
};

struct FBFBossLookAtOptions
{
	bool bForced = false;
	bool bWindowOpen = false;
	bool bWatching = false;
	EBFBossLookAtAim WindowAim{};
	// The place the target had when the window opened.
	TOptional<FVector> KeptPoint;
	// The pitch the head had then.
	float KeptPitch = 0.f;
	TOptional<FVector> TargetPoint;
};

struct FBFBossLookAtChoice
{
	EBFBossLookAtSource Source = EBFBossLookAtSource::None;
	// Empty while the head keeps its angles.
	TOptional<FVector> Point;
	// Set while only the yaw follows Point.
	TOptional<float> Pitch;
};

// How the chain brings the head to its aim. The last bone of the chain, the head, always aims at the target.
struct FBFBossLookAtNeck
{
	// Each bone's part of the turn, root to tip.
	TArray<float> Shares;
	// 0: the neck bones aim at the target and lose part of the clip's curve. 1: they turn only sideways and keep the curve.
	float Sideways = 0.f;
	// How far the neck goes up at its root.
	float LiftDegrees = 0.f;

	bool operator==(const FBFBossLookAtNeck& Other) const = default;
};

// What the watch measures from a point that the look-at does not move, ahead of the boss's origin.
struct FBFBossLookAtSteadyPoint
{
	float ForwardDistance = 0.f;
	// A target this close to the point is watched from the point, one at FarDistance from the head, one between from both.
	float CloseDistance = 0.f;
	float FarDistance = 0.f;
	// The same from the head. The direction from the head to a target under it means nothing.
	float HeadCloseDistance = 0.f;
	float HeadFarDistance = 0.f;
	// How far past the line straight behind the point the target goes before the head swings over to its side.
	float SideSwitchDegrees = 0.f;
};

struct FBFBossLookAtMotion
{
	FBFBossLookAtAngles Angles;
	// Degrees per second.
	FBFBossLookAtAngles Speed;
	// The yaw of the last goal, which the angles may still be on their way to.
	float GoalYaw = 0.f;
	float Weight = 0.f;
	FBFBossLookAtNeck Neck;

	// The blend that brought the weight and the neck here. A new goal starts a new blend from what the head shows.
	float FromWeight = 0.f;
	float ToWeight = 0.f;
	FBFBossLookAtNeck FromNeck;
	FBFBossLookAtNeck ToNeck;
	float Progress = 1.f;
	// The maximum speed this blend goes on under. 0 if there is none.
	float MaxTurnDegreesPerSecond = 0.f;
};

struct FBFBossLookAtGoal
{
	FBFBossLookAtAngles Angles;
	float Weight = 0.f;
	FBFBossLookAtNeck Neck;
	float FollowDegreesPerSecond = 0.f;
	float FollowEaseSeconds = 0.f;
	float BlendSeconds = 0.f;
	// 0 leaves the turn to the follow speed and the blend, once the blend that takes over from a goal with a maximum has ended.
	float MaxTurnDegreesPerSecond = 0.f;
};

namespace BFBossLookAtRules
{
	BOSSFIGHT_API FBFBossLookAtChoice ChooseAim(const FBFBossLookAtOptions& Options);
	// Whether an attack that runs has come to the part where the boss watches again. MontagePosition is unset once the attack's montage is gone, which
	// is after its end.
	BOSSFIGHT_API bool WatchesInAttack(bool bWatchAfterFollowThrough, TOptional<float> MontagePosition, float FollowThroughEnd);
	BOSSFIGHT_API FBFBossLookAtAngles AnglesToTarget(const FVector& PivotLocal, const FVector& TargetLocal);
	// The direction to aim in from Origin.
	BOSSFIGHT_API FVector AimDirection(const FVector& OriginLocal, const FVector& TargetLocal, const FBFBossLookAtNearest& Nearest);
	BOSSFIGHT_API bool IsBeyondYawLimit(const FBFBossLookAtAngles& ToTarget, const FBFBossLookAtLimits& Limits);
	BOSSFIGHT_API FBFBossLookAtAngles DesiredAngles(const FBFBossLookAtAngles& ToTarget, const FBFBossLookAtLimits& Limits);
	// DesiredAngles for the watch. The pivot is on the head, so the head's own turn and the clip's sway change the direction to a target that stands
	// still, by more than the limits when it is close. The side of the head and the direction to a close target therefore come from the steady point.
	BOSSFIGHT_API FBFBossLookAtAngles WatchAngles(const FVector& PivotLocal, const FVector& TargetLocal, const FBFBossLookAtMotion& Motion,
		const FBFBossLookAtSteadyPoint& Steady, const FBFBossLookAtLimits& Limits);
	BOSSFIGHT_API FBFBossLookAtAngles StepToward(const FBFBossLookAtAngles& Current, const FBFBossLookAtAngles& Desired, float MaxDegreesPerSecond, float DeltaSeconds);
	// The speed after one frame of a follow that takes EaseSeconds to reach MaxDegreesPerSecond and to stop from it. It is slow enough to stop on Desired.
	BOSSFIGHT_API FBFBossLookAtAngles EaseSpeed(const FBFBossLookAtAngles& Speed, const FBFBossLookAtAngles& Current, const FBFBossLookAtAngles& Desired,
		float MaxDegreesPerSecond, float EaseSeconds, float DeltaSeconds);
	BOSSFIGHT_API FVector AimPoint(const FVector& PivotLocal, const FBFBossLookAtAngles& Angles, float Distance);
	BOSSFIGHT_API float StepAlpha(float Current, float Target, float BlendSeconds, float DeltaSeconds);
	// The blend time for a step from Current toward Target: BlendOutSeconds when falling, if set, else BlendInSeconds.
	BOSSFIGHT_API float BlendSeconds(float Current, float Target, float BlendInSeconds, float BlendOutSeconds);
	// The weight shown for a linear blend: eased so the head starts and stops moving gently.
	BOSSFIGHT_API float EaseAlpha(float Linear);
	// The turn away from the clip that shows: the angles by the weight.
	BOSSFIGHT_API FBFBossLookAtAngles ShownTurn(const FBFBossLookAtMotion& Motion);
	// One frame of the head's way to the goal. A frame in which the shown turn would pass the maximum speed runs slower.
	BOSSFIGHT_API FBFBossLookAtMotion Advance(const FBFBossLookAtMotion& Current, const FBFBossLookAtGoal& Goal, float DeltaSeconds);
	BOSSFIGHT_API TArray<float> SequentialWeights(TConstArrayView<float> Shares);
	// The neck between attacks. The rig's result shows by the weight, so its lift is the larger the smaller the weight is, up to a right angle.
	BOSSFIGHT_API FBFBossLookAtNeck WatchNeck(TConstArrayView<float> Shares, float ShownLiftDegrees, float Weight);
	// How far each bone aims at the target, one after another from the root.
	BOSSFIGHT_API TArray<float> AimWeights(const FBFBossLookAtNeck& Neck);
	// Each bone's part of the head's whole yaw that it turns sideways. 0 for the head.
	BOSSFIGHT_API TArray<float> SidewaysTurns(const FBFBossLookAtNeck& Neck);
}
