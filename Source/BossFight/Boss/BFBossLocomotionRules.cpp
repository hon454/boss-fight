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

	bool ShouldTrack(float MontagePosition, float StartPosition)
	{
		return MontagePosition >= StartPosition - UE_KINDA_SMALL_NUMBER;
	}

	float SlowTowardAim(float DegreesPerSecond, float YawLeft, float EaseSeconds)
	{
		return EaseSeconds > 0.f ? FMath::Min(DegreesPerSecond, FMath::Abs(YawLeft) / EaseSeconds) : DegreesPerSecond;
	}

	float HitTurnRate(float DegreesPerSecond, float MontagePosition, float SlowdownStart, float End)
	{
		return End > 0.f ? DegreesPerSecond * (1.f - FMath::SmoothStep(FMath::Min(SlowdownStart, End), End, MontagePosition)) : DegreesPerSecond;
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

	float DistanceAhead(const FVector& Location, float FacingYaw, const FVector& Place)
	{
		return static_cast<float>(FVector::DotProduct(Place - Location, FRotator(0.f, FacingYaw, 0.f).Vector()));
	}

	float AdvanceStay(FVector& StayPlace, float StaySeconds, const FVector& Location, float Radius, float DeltaTime)
	{
		if (FVector::Dist2D(Location, StayPlace) <= Radius)
		{
			return StaySeconds + DeltaTime;
		}
		StayPlace = Location;
		return 0.f;
	}

	bool LandsPaw(bool& bInTheAir, float Rise, float StepRise, float ContactGap)
	{
		if (bInTheAir && Rise <= ContactGap)
		{
			bInTheAir = false;
			return true;
		}
		bInTheAir |= Rise >= StepRise;
		return false;
	}

	bool IsStepDue(float Position, float StepPosition, float Length, float Lead)
	{
		const float Ahead = StepPosition - Position;
		return (Ahead > 0.f ? Ahead : Ahead + Length) <= Lead;
	}
}
