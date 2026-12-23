#include "Boss/BFBossProjectileRules.h"

namespace BFBossProjectileRules
{
	FVector StraightPosition(const FVector& Origin, const FVector& Direction, float Speed, float Age)
	{
		return Origin + Direction.GetSafeNormal() * Speed * FMath::Max(Age, 0.f);
	}

	float StraightRadius(float StartRadius, float EndRadius, float Range, float Traveled)
	{
		const float Alpha = Range > UE_KINDA_SMALL_NUMBER ? FMath::Clamp(Traveled / Range, 0.f, 1.f) : 1.f;
		return FMath::Lerp(StartRadius, EndRadius, Alpha);
	}

	bool IsStraightSpent(float Speed, float Range, float Age)
	{
		return Speed * Age >= Range;
	}

	FVector LobPosition(const FVector& Start, const FVector& Landing, float ArcHeight, float Alpha)
	{
		const float Clamped = FMath::Clamp(Alpha, 0.f, 1.f);
		return FMath::Lerp(Start, Landing, Clamped) + FVector::UpVector * (4.f * ArcHeight * Clamped * (1.f - Clamped));
	}

	bool CanHitAgain(double LastHitTime, double Now, float MinInterval)
	{
		return Now - LastHitTime >= MinInterval;
	}

	int32 CountEmissions(float PreviousAge, float Age, float Interval)
	{
		if (Age < 0.f || Age <= PreviousAge)
		{
			return 0;
		}
		if (Interval <= UE_KINDA_SMALL_NUMBER)
		{
			return PreviousAge < 0.f ? 1 : 0;
		}
		const int32 Before = PreviousAge < 0.f ? 0 : FMath::FloorToInt32(PreviousAge / Interval) + 1;
		const int32 Through = FMath::FloorToInt32(Age / Interval) + 1;
		return FMath::Max(Through - Before, 0);
	}

	FVector LevelDirection(const FVector& Direction, bool bLevel)
	{
		const FVector Flat = bLevel ? FVector(Direction.X, Direction.Y, 0.f) : Direction;
		return Flat.GetSafeNormal();
	}

	FVector AimDirection(const FVector& Forward, const FVector& ToTarget, float MaxAngleDegrees)
	{
		const FVector Axis = Forward.GetSafeNormal();
		const FVector Wanted = ToTarget.GetSafeNormal();
		if (Wanted.IsNearlyZero() || Axis.IsNearlyZero())
		{
			return Axis.IsNearlyZero() ? Wanted : Axis;
		}
		const float MaxRadians = FMath::DegreesToRadians(FMath::Max(MaxAngleDegrees, 0.f));
		const float Angle = FMath::Acos(FMath::Clamp(FVector::DotProduct(Axis, Wanted), -1.f, 1.f));
		if (Angle <= MaxRadians)
		{
			return Wanted;
		}
		// Turn Axis toward Wanted by MaxRadians in the plane the two share. Opposite vectors pick any plane through Axis.
		FVector Side = Wanted - Axis * FVector::DotProduct(Axis, Wanted);
		if (!Side.Normalize())
		{
			Side = FVector::CrossProduct(Axis, FMath::Abs(Axis.Z) < 0.9f ? FVector::UpVector : FVector::ForwardVector).GetSafeNormal();
		}
		return (Axis * FMath::Cos(MaxRadians) + Side * FMath::Sin(MaxRadians)).GetSafeNormal();
	}

	FVector FanDirection(const FVector& Direction, const FVector& Side, float FanDegrees, int32 Index, int32 Count)
	{
		const FVector Axis = Direction.GetSafeNormal();
		FVector Across = Side - Axis * FVector::DotProduct(Axis, Side);
		if (Count <= 1 || !Across.Normalize())
		{
			return Axis;
		}
		const double Angle = FMath::DegreesToRadians(static_cast<double>(FanDegrees) * (static_cast<double>(Index) / (Count - 1) - 0.5));
		return Axis * FMath::Cos(Angle) + Across * FMath::Sin(Angle);
	}
}
