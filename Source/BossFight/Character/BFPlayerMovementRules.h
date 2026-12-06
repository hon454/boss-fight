#pragma once

#include "Character/BFDodgeRollDirection.h"
#include "GameplayTagContainer.h"

namespace BFPlayerMovementRules
{
	BOSSFIGHT_API bool HasMoveInput(const FVector2D& MoveInput);
	BOSSFIGHT_API bool IsWalkInput(const FVector2D& MoveInput, float WalkInputThreshold);
	BOSSFIGHT_API bool IsSprintExhausted(bool bWasExhausted, bool bDodgeButtonHeld, float Stamina);
	BOSSFIGHT_API bool ShouldSprint(bool bLongHolding, bool bHasMoveInput, bool bExhausted);
	BOSSFIGHT_API FGameplayTag SelectDodgeInputTag(bool bHasMoveInput);
	BOSSFIGHT_API EBFDodgeRollDirection SelectLockOnDodgeRollDirection(float InputAngleFromTarget, float ForwardLimit, float SideLimit);
	BOSSFIGHT_API float GetDodgeRollDirectionYaw(EBFDodgeRollDirection Direction);
	BOSSFIGHT_API float GetLockOnDodgeRollFacingYaw(float InputYaw, EBFDodgeRollDirection Direction);
	BOSSFIGHT_API float SelectLockOnStrafeClipDirection(float MoveDirection, float CurrentClipDirection, float SideClipAngle, float BackClipAngle, float Hysteresis);
	BOSSFIGHT_API float GetOrientationWarpAngle(float MoveDirection, float ClipDirection);
}
