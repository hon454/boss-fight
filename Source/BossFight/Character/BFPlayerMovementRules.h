#pragma once

#include "Character/BFDodgeRollDirection.h"
#include "Character/BFLocomotionGait.h"
#include "GameplayTagContainer.h"

struct FBFLocomotionTransitionInput
{
	bool bHasMoveIntent = false;
	float GroundSpeed = 0.f;
	float MoveSpeedThreshold = 0.f;
	float StopSpeedThreshold = 0.f;
	bool bCanStop = false;
	bool bStopClipFinished = false;
};

struct FBFBraking
{
	float Deceleration = 0.f;
	float Friction = 0.f;
};

struct FBFStopBrakingPoint
{
	float Speed = 0.f;
	FBFBraking Braking;
};

struct FBFMaxWalkSpeeds
{
	float Walk = 0.f;
	float Run = 0.f;
	float Sprint = 0.f;
	float LockOnWalk = 0.f;
	float LockOnRun = 0.f;
};

struct FBFTurnInPlaceSettings
{
	float StartAngle = 0.f;
	float HalfTurnClipAngle = 0.f;
	float QuarterTurnSeconds = 0.f;
	float HalfTurnSeconds = 0.f;
	float ClipSeconds = 0.f;
	float SprintStopDelaySeconds = 0.f;
};

// A step that turns the standing body to the lock-on point. The body turns in the first TurnSeconds and the clip settles in the rest.
struct FBFTurnInPlace
{
	bool bPlaying = false;
	bool bRight = false;
	bool bHalfTurn = false;
	float Angle = 0.f;
	float TurnSeconds = 0.f;
	float Seconds = 0.f;
};

// After a locked-on sprint the body keeps the way it ran until SecondsLeft runs out.
struct FBFSprintStopHold
{
	bool bFacesSprint = false;
	TOptional<float> SecondsLeft;
};

struct FBFSprintStopInput
{
	bool bSprinting = false;
	// Locked on and neither sprinting nor in an action.
	bool bCanTurn = false;
	bool bHasMoveInput = false;
	bool bGuarding = false;
	float AngleOff = 0.f;
};

struct FBFLocomotionTransitions
{
	bool bShouldEnterMove = false;
	bool bShouldEnterStop = false;
	bool bShouldEnterIdle = false;
	bool bShouldLeaveStop = false;
};

namespace BFPlayerMovementRules
{
	BOSSFIGHT_API bool HasMoveInput(const FVector2D& MoveInput);
	BOSSFIGHT_API bool IsWalkInput(const FVector2D& MoveInput, float WalkInputThreshold);
	BOSSFIGHT_API bool ShouldWalk(bool bWalkHeld, const FVector2D& MoveInput, float WalkInputThreshold);
	BOSSFIGHT_API bool IsMoving(float GroundSpeed, float MoveSpeedThreshold);
	BOSSFIGHT_API float SelectMaxWalkSpeed(bool bSprinting, bool bLockedOn, bool bWalkInput, bool bForceWalk, const FBFMaxWalkSpeeds& Speeds);
	BOSSFIGHT_API FBFLocomotionTransitions SelectLocomotionTransitions(const FBFLocomotionTransitionInput& Input);
	BOSSFIGHT_API EBFLocomotionGait SelectLocomotionGait(float GroundSpeed, float WalkSpeed, float RunSpeed, float SprintSpeed);
	BOSSFIGHT_API bool ShouldUseStopBraking(bool bHasMoveInput, bool bWasMovingByInput, bool bLockedOn, bool bDodging);
	BOSSFIGHT_API FBFBraking InterpolateStopBraking(float Speed, const FBFStopBrakingPoint& Walk, const FBFStopBrakingPoint& Run, const FBFStopBrakingPoint& Sprint);
	BOSSFIGHT_API bool IsSprintExhausted(bool bWasExhausted, bool bDodgeButtonHeld, float Stamina);
	BOSSFIGHT_API bool ShouldSprint(bool bLongHolding, bool bHasMoveInput, bool bExhausted);
	BOSSFIGHT_API FGameplayTag SelectDodgeInputTag(bool bHasMoveInput);
	BOSSFIGHT_API bool CanStartDodge(const FGameplayTagContainer& OwnedTags, const FGameplayTag& DodgeStateTag, const FGameplayTag& DodgeCancelWindowTag);
	BOSSFIGHT_API EBFDodgeRollDirection SelectLockOnDodgeRollDirection(float InputAngleFromTarget, float ForwardLimit, float SideLimit);
	BOSSFIGHT_API float GetDodgeRollDirectionYaw(EBFDodgeRollDirection Direction);
	BOSSFIGHT_API float GetLockOnDodgeRollFacingYaw(float InputYaw, EBFDodgeRollDirection Direction);
	BOSSFIGHT_API float StepLockOnFacingYaw(float CurrentYaw, const TOptional<float>& TargetYaw, float TurnRateYaw, float DeltaSeconds);
	BOSSFIGHT_API float GetTurnInPlaceSeconds(float Angle, const FBFTurnInPlaceSettings& Settings);
	BOSSFIGHT_API void AdvanceSprintStopHold(FBFSprintStopHold& Hold, const FBFTurnInPlaceSettings& Settings, const FBFSprintStopInput& Input, float DeltaSeconds);
	// Starts a turn at StartAngle unless bHeld, goes on with the one that plays, and returns the yaw of the body. The turn begins the
	// step after the start, so that the first pose of the clip is there when the body begins to turn.
	BOSSFIGHT_API float StepTurnInPlace(FBFTurnInPlace& Turn, const FBFTurnInPlaceSettings& Settings, float CurrentYaw, const TOptional<float>& TargetYaw, bool bHeld, float DeltaSeconds);
	// ClipTurnEnd: the time in the clip at which its root has finished the turn.
	BOSSFIGHT_API float GetTurnInPlaceClipTime(const FBFTurnInPlace& Turn, float ClipSeconds, float ClipTurnEnd, float ClipLength);
	// The share of the clip in the pose. A clip steps through 90 or 180 degrees, and a part of it blended with the standing pose steps
	// through the same part of its angle, so the planted foot stays where it is at every angle.
	BOSSFIGHT_API float GetTurnInPlacePoseWeight(const FBFTurnInPlace& Turn);
	BOSSFIGHT_API float SelectLockOnStrafeClipDirection(float MoveDirection, float CurrentClipDirection, float SideClipAngle, float BackClipAngle, float Hysteresis);
	BOSSFIGHT_API float GetOrientationWarpAngle(float MoveDirection, float ClipDirection);
}
