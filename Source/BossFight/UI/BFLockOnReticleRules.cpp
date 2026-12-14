#include "UI/BFLockOnReticleRules.h"

namespace BFLockOnReticleRules
{
	FBFLockOnReticleAppearance GetAcquireAppearance(const FBFLockOnReticleTiming& Timing, float SecondsSinceAcquire)
	{
		const float Progress = Timing.AcquireSeconds > 0.f ? FMath::Clamp(SecondsSinceAcquire / Timing.AcquireSeconds, 0.f, 1.f) : 1.f;
		const float Remaining = FMath::Pow(1.f - Progress, Timing.AcquireEaseExponent);
		FBFLockOnReticleAppearance Result;
		Result.Scale = 1.f + (Timing.AcquireStartScale - 1.f) * Remaining;
		Result.Opacity = 1.f - (1.f - Timing.AcquireStartOpacity) * Remaining;
		return Result;
	}

	float GetReleaseOpacity(const FBFLockOnReticleTiming& Timing, float StartOpacity, float SecondsSinceRelease)
	{
		const float Progress = Timing.ReleaseSeconds > 0.f ? FMath::Clamp(SecondsSinceRelease / Timing.ReleaseSeconds, 0.f, 1.f) : 1.f;
		return StartOpacity * (1.f - Progress);
	}

	FBFLockOnReticleState Advance(const FBFLockOnReticleState& State, const FBFLockOnReticleTiming& Timing, bool bLockedOn, float DeltaSeconds)
	{
		FBFLockOnReticleState Result = State;
		if (bLockedOn)
		{
			Result.PhaseSeconds = State.Phase == EBFLockOnReticlePhase::Locked ? State.PhaseSeconds + DeltaSeconds : 0.f;
			Result.Phase = EBFLockOnReticlePhase::Locked;
			Result.Appearance = GetAcquireAppearance(Timing, Result.PhaseSeconds);
			return Result;
		}
		if (State.Phase == EBFLockOnReticlePhase::Hidden)
		{
			return Result;
		}
		if (State.Phase == EBFLockOnReticlePhase::Locked)
		{
			Result.PhaseSeconds = 0.f;
			Result.ReleaseStartOpacity = State.Appearance.Opacity;
		}
		else
		{
			Result.PhaseSeconds = State.PhaseSeconds + DeltaSeconds;
		}
		Result.Phase = Result.PhaseSeconds < Timing.ReleaseSeconds ? EBFLockOnReticlePhase::Releasing : EBFLockOnReticlePhase::Hidden;
		Result.Appearance.Opacity = GetReleaseOpacity(Timing, Result.ReleaseStartOpacity, Result.PhaseSeconds);
		return Result;
	}

	bool IsOnScreen(const TOptional<FVector2D>& ScreenPosition, const FVector2D& ViewportSize)
	{
		return ScreenPosition.IsSet()
			&& ScreenPosition->X >= 0.0 && ScreenPosition->X <= ViewportSize.X
			&& ScreenPosition->Y >= 0.0 && ScreenPosition->Y <= ViewportSize.Y;
	}
}
