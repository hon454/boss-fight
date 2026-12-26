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
	BOSSFIGHT_API float AimedFacingYaw(const FVector& Location, const FVector& Target, float AimYawDegrees);
	BOSSFIGHT_API float TurnWarpYaw(float TurnStartYaw, float SignedYawFromTurnStart, float MaxWarpAngle);
	// True when a turn of SignedYaw plays the small turn clip: its size is at most SmallTurnMaxAngle and the clip exists.
	BOSSFIGHT_API bool UseSmallTurn(float SignedYaw, float SmallTurnMaxAngle, bool bHasSmallTurn);
	// How much of the way to Place is left along the facing. Zero or less once the boss is level with it, also beside it.
	BOSSFIGHT_API float DistanceAhead(const FVector& Location, float FacingYaw, const FVector& Place);
	// How long the boss has stayed within Radius of StayPlace. Farther away the count starts again from 0 and StayPlace becomes Location.
	BOSSFIGHT_API float AdvanceStay(FVector& StayPlace, float StaySeconds, const FVector& Location, float Radius, float DeltaTime);
}
