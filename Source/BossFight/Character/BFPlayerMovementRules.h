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
	BOSSFIGHT_API float SelectLockOnStrafeClipDirection(float MoveDirection, float CurrentClipDirection, float SideClipAngle, float BackClipAngle, float Hysteresis);
	BOSSFIGHT_API float GetOrientationWarpAngle(float MoveDirection, float ClipDirection);
}
