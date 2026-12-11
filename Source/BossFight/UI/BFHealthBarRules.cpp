#include "UI/BFHealthBarRules.h"

namespace BFHealthBarRules
{
	float GetFillPercent(float Current, float Max)
	{
		return Max > 0.f ? FMath::Clamp(Current / Max, 0.f, 1.f) : 0.f;
	}

	float GetBarLength(float Max, float LengthPerPoint, float MaxLength)
	{
		return FMath::Clamp(Max * LengthPerPoint, 0.f, MaxLength);
	}

	float AdvanceDisplayedFill(float Displayed, float Target, float DeltaSeconds, float RiseSmoothingSeconds)
	{
		constexpr float SnapDistance = 0.0005f;
		if (Target <= Displayed || RiseSmoothingSeconds <= 0.f || Target - Displayed <= SnapDistance)
		{
			return Target;
		}
		const float Alpha = 1.f - FMath::Exp(-FMath::Max(DeltaSeconds, 0.f) / RiseSmoothingSeconds);
		return FMath::Min(Target, Displayed + (Target - Displayed) * Alpha);
	}

	FBFDelayedFill OnFillChanged(const FBFDelayedFill& Delayed, float OldFill, float NewFill, float HoldSeconds, bool bContinuousDrain)
	{
		FBFDelayedFill Result = Delayed;
		if (bContinuousDrain && NewFill < OldFill)
		{
			if (Result.Percent <= OldFill + UE_KINDA_SMALL_NUMBER)
			{
				Result.Percent = NewFill;
				Result.HoldSecondsLeft = 0.f;
			}
			return Result;
		}
		if (NewFill < OldFill)
		{
			Result.HoldSecondsLeft = HoldSeconds;
		}
		if (NewFill >= Result.Percent)
		{
			Result.Percent = NewFill;
			Result.HoldSecondsLeft = 0.f;
		}
		return Result;
	}

	FBFDelayedFill Advance(const FBFDelayedFill& Delayed, float Fill, float DeltaSeconds, float DrainPerSecond)
	{
		FBFDelayedFill Result = Delayed;
		if (Result.Percent <= Fill)
		{
			Result.Percent = Fill;
			Result.HoldSecondsLeft = 0.f;
			return Result;
		}

		float DrainSeconds = DeltaSeconds;
		if (Result.HoldSecondsLeft > 0.f)
		{
			const float Held = FMath::Min(Result.HoldSecondsLeft, DeltaSeconds);
			Result.HoldSecondsLeft -= Held;
			DrainSeconds -= Held;
		}
		if (DrainSeconds > 0.f)
		{
			Result.Percent = FMath::Max(Fill, Result.Percent - DrainPerSecond * DrainSeconds);
		}
		return Result;
	}
}
