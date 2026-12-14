#pragma once

#include "CoreMinimal.h"

struct FBFLockOnReticleTiming
{
	float AcquireSeconds = 0.f;
	float AcquireStartScale = 1.f;
	float AcquireStartOpacity = 1.f;
	float AcquireEaseExponent = 1.f;
	float ReleaseSeconds = 0.f;
};

struct FBFLockOnReticleAppearance
{
	float Scale = 1.f;
	float Opacity = 0.f;
};

enum class EBFLockOnReticlePhase : uint8
{
	Hidden,
	Locked,
	Releasing
};

struct FBFLockOnReticleState
{
	EBFLockOnReticlePhase Phase = EBFLockOnReticlePhase::Hidden;
	float PhaseSeconds = 0.f;
	float ReleaseStartOpacity = 0.f;
	FBFLockOnReticleAppearance Appearance;
};

namespace BFLockOnReticleRules
{
	BOSSFIGHT_API FBFLockOnReticleAppearance GetAcquireAppearance(const FBFLockOnReticleTiming& Timing, float SecondsSinceAcquire);
	BOSSFIGHT_API float GetReleaseOpacity(const FBFLockOnReticleTiming& Timing, float StartOpacity, float SecondsSinceRelease);
	BOSSFIGHT_API FBFLockOnReticleState Advance(const FBFLockOnReticleState& State, const FBFLockOnReticleTiming& Timing, bool bLockedOn, float DeltaSeconds);
	BOSSFIGHT_API bool IsOnScreen(const TOptional<FVector2D>& ScreenPosition, const FVector2D& ViewportSize);
}
