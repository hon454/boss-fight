#pragma once

#include "CoreMinimal.h"
#include "BFBossLocomotionRules.generated.h"

UENUM()
enum class EBFBossMove : uint8
{
	Stop,
	Walk,
	TurnLeft,
	TurnRight
};

namespace BFBossLocomotionRules
{
	BOSSFIGHT_API float SignedYawToTarget(const FVector& Location, float FacingYaw, const FVector& Target);
	// True when the target is at least TurnStartAngle off the facing: the boss turns in place before it walks.
	BOSSFIGHT_API bool ShouldTurn(float SignedYaw, float TurnStartAngle);
	BOSSFIGHT_API EBFBossMove ChooseMove(float SignedYaw, float Distance, float StopDistance, float TurnStartAngle, bool bFacingLocked);
	BOSSFIGHT_API bool CanLeaveTurn(float Position, float Length, float InterruptibleBeforeEnd);
	BOSSFIGHT_API float FacingLockTime(float HitWindowStart, float Lead);
	// The lock follows the montage position, so a hitstop or a play rate stretches it with the hit window.
	BOSSFIGHT_API bool ShouldLockFacing(float MontagePosition, float LockPosition);
	BOSSFIGHT_API float AimedFacingYaw(const FVector& Location, const FVector& Target, float AimYawDegrees);
	BOSSFIGHT_API float TurnWarpYaw(float TurnStartYaw, float SignedYawFromTurnStart, float MaxWarpAngle);
	// True when a turn of SignedYaw plays the small turn clip: its size is at most SmallTurnMaxAngle and the clip exists.
	BOSSFIGHT_API bool UseSmallTurn(float SignedYaw, float SmallTurnMaxAngle, bool bHasSmallTurn);
}
