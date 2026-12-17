#include "Boss/BFBossLookAtRules.h"

#include "Boss/BFBossLookAtSettings.h"

namespace BFBossLookAtRules
{
	FBFBossLookAtAngles AnglesToTarget(const FVector& PivotLocal, const FVector& TargetLocal)
	{
		const FVector Direction = TargetLocal - PivotLocal;
		if (Direction.IsNearlyZero())
		{
			return {};
		}
		const FRotator Rotation = Direction.Rotation();
		return { static_cast<float>(FRotator::NormalizeAxis(Rotation.Yaw)), static_cast<float>(FRotator::NormalizeAxis(Rotation.Pitch)) };
	}

	bool IsBeyondYawLimit(const FBFBossLookAtAngles& ToTarget, const FBFBossLookAtLimits& Limits)
	{
		return FMath::Abs(ToTarget.Yaw) > Limits.YawLimitDegrees;
	}

	FBFBossLookAtAngles DesiredAngles(const FBFBossLookAtAngles& ToTarget, const FBFBossLookAtLimits& Limits)
	{
		if (IsBeyondYawLimit(ToTarget, Limits) && Limits.BeyondLimit == EBFBossLookAtBeyondLimit::ReturnForward)
		{
			return {};
		}
		return { FMath::Clamp(ToTarget.Yaw, -Limits.YawLimitDegrees, Limits.YawLimitDegrees),
			FMath::Clamp(ToTarget.Pitch, -Limits.PitchDownLimitDegrees, Limits.PitchUpLimitDegrees) };
	}

	FBFBossLookAtAngles StepToward(const FBFBossLookAtAngles& Current, const FBFBossLookAtAngles& Desired, float MaxDegreesPerSecond, float DeltaSeconds)
	{
		const FVector2D From(Current.Yaw, Current.Pitch);
		const FVector2D Delta = FVector2D(Desired.Yaw, Desired.Pitch) - From;
		const double MaxStep = FMath::Max(0.f, MaxDegreesPerSecond) * FMath::Max(0.f, DeltaSeconds);
		const double Length = Delta.Size();
		if (Length <= MaxStep || Length <= UE_KINDA_SMALL_NUMBER)
		{
			return Desired;
		}
		const FVector2D To = From + Delta * (MaxStep / Length);
		return { static_cast<float>(To.X), static_cast<float>(To.Y) };
	}

	FVector AimPoint(const FVector& PivotLocal, const FBFBossLookAtAngles& Angles, float Distance)
	{
		return PivotLocal + FRotator(Angles.Pitch, Angles.Yaw, 0.f).Vector() * Distance;
	}

	float StepAlpha(float Current, float Target, float BlendSeconds, float DeltaSeconds)
	{
		if (BlendSeconds <= 0.f)
		{
			return Target;
		}
		return FMath::FInterpConstantTo(Current, Target, DeltaSeconds, 1.f / BlendSeconds);
	}

	float BlendSeconds(float Current, float Target, float BlendInSeconds, float BlendOutSeconds)
	{
		return Target < Current && BlendOutSeconds > 0.f ? BlendOutSeconds : BlendInSeconds;
	}

	float EaseAlpha(float Linear)
	{
		return FMath::SmoothStep(0.f, 1.f, Linear);
	}

	TArray<float> SequentialWeights(TConstArrayView<float> Shares)
	{
		TArray<float> Weights;
		Weights.SetNumZeroed(Shares.Num());
		float Remaining = 0.f;
		for (int32 Index = Shares.Num() - 1; Index >= 0; --Index)
		{
			Remaining += FMath::Max(0.f, Shares[Index]);
			Weights[Index] = Remaining > 0.f ? FMath::Max(0.f, Shares[Index]) / Remaining : 0.f;
		}
		return Weights;
	}
}
