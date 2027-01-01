#pragma once

#include "CoreMinimal.h"

namespace BFBossLocomotionRules
{
	BOSSFIGHT_API float SignedYawToTarget(const FVector& Location, float FacingYaw, const FVector& Target);
	BOSSFIGHT_API bool CanLeaveTurn(float Position, float Length, float InterruptibleBeforeEnd);
	BOSSFIGHT_API float FacingLockTime(float HitWindowStart, float Lead);
	// The lock follows the montage position, so a hitstop or a play rate stretches it with the hit window.
	BOSSFIGHT_API bool ShouldLockFacing(float MontagePosition, float LockPosition);
	// True from StartPosition of the montage on.
	BOSSFIGHT_API bool ShouldTrack(float MontagePosition, float StartPosition);
	// Slows a turn down over its last yaw, so that it reaches the aim without a stop in one frame.
	BOSSFIGHT_API float SlowTowardAim(float DegreesPerSecond, float YawLeft, float EaseSeconds);
	// The turn rate after the facing locks. It falls from SlowdownStart on and is 0 from End on (montage seconds). An End of 0 keeps the rate.
	BOSSFIGHT_API float HitTurnRate(float DegreesPerSecond, float MontagePosition, float SlowdownStart, float End);
	BOSSFIGHT_API float AimedFacingYaw(const FVector& Location, const FVector& Target, float AimYawDegrees);
	BOSSFIGHT_API float TurnWarpYaw(float TurnStartYaw, float SignedYawFromTurnStart, float MaxWarpAngle);
	// True when a turn of SignedYaw plays the small turn clip: its size is at most SmallTurnMaxAngle and the clip exists.
	BOSSFIGHT_API bool UseSmallTurn(float SignedYaw, float SmallTurnMaxAngle, bool bHasSmallTurn);
	// How much of the way to Place is left along the facing. Zero or less once the boss is level with it, also beside it.
	BOSSFIGHT_API float DistanceAhead(const FVector& Location, float FacingYaw, const FVector& Place);
	// How long the boss has stayed within Radius of StayPlace. Farther away the count starts again from 0 and StayPlace becomes Location.
	BOSSFIGHT_API float AdvanceStay(FVector& StayPlace, float StaySeconds, const FVector& Location, float Radius, float DeltaTime);
	// True once a paw that was in the air is down. Rise is its height over where it stands. It is in the air from StepRise on and down within ContactGap.
	BOSSFIGHT_API bool LandsPaw(bool& bInTheAir, float Rise, float StepRise, float ContactGap);
	// True when a looping montage of Length reaches StepPosition at most Lead seconds after Position. A step at Position has been played.
	BOSSFIGHT_API bool IsStepDue(float Position, float StepPosition, float Length, float Lead);
}
