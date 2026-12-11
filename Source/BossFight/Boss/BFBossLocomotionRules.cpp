#include "Boss/BFBossLocomotionRules.h"

namespace BFBossLocomotionRules
{
	float SignedYawToTarget(const FVector& Location, float FacingYaw, const FVector& Target)
	{
		const FVector ToTarget = Target - Location;
		if (ToTarget.SizeSquared2D() < UE_KINDA_SMALL_NUMBER)
		{
			return 0.f;
		}
		const float TargetYaw = FMath::RadiansToDegrees(FMath::Atan2(ToTarget.Y, ToTarget.X));
		return FRotator::NormalizeAxis(TargetYaw - FacingYaw);
	}

	bool ShouldTurn(float SignedYaw, float TurnStartAngle)
	{
		return FMath::Abs(SignedYaw) >= TurnStartAngle;
	}

	EBFBossMove ChooseMove(float SignedYaw, float Distance, float StopDistance, float TurnStartAngle, bool bFacingLocked)
	{
		if (bFacingLocked)
		{
			return EBFBossMove::Stop;
		}
		if (ShouldTurn(SignedYaw, TurnStartAngle))
		{
			return SignedYaw < 0.f ? EBFBossMove::TurnLeft : EBFBossMove::TurnRight;
		}
		return Distance > StopDistance ? EBFBossMove::Walk : EBFBossMove::Stop;
	}

	bool CanLeaveTurn(float Position, float Length, float InterruptibleBeforeEnd)
	{
		return Position >= Length - InterruptibleBeforeEnd;
	}

	float FacingLockTime(float HitWindowStart, float Lead)
	{
		return FMath::Max(HitWindowStart - Lead, 0.f);
	}

	bool ShouldLockFacing(float MontagePosition, float LockPosition)
	{
		return MontagePosition >= LockPosition - UE_KINDA_SMALL_NUMBER;
	}

	float AimedFacingYaw(const FVector& Location, const FVector& Target, float AimYawDegrees)
	{
		return FRotator::NormalizeAxis(SignedYawToTarget(Location, 0.f, Target) - AimYawDegrees);
	}

	float TurnWarpYaw(float TurnStartYaw, float SignedYawFromTurnStart, float MaxWarpAngle)
	{
		return FRotator::NormalizeAxis(TurnStartYaw + FMath::Clamp(SignedYawFromTurnStart, -MaxWarpAngle, MaxWarpAngle));
	}

	bool UseSmallTurn(float SignedYaw, float SmallTurnMaxAngle, bool bHasSmallTurn)
	{
		return bHasSmallTurn && FMath::Abs(SignedYaw) <= SmallTurnMaxAngle;
	}
}
