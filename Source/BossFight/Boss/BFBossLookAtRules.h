#pragma once

#include "CoreMinimal.h"

struct FBFBossLookAtLimits;

struct FBFBossLookAtAngles
{
	float Yaw = 0.f;
	float Pitch = 0.f;
};

namespace BFBossLookAtRules
{
	BOSSFIGHT_API FBFBossLookAtAngles AnglesToTarget(const FVector& PivotLocal, const FVector& TargetLocal);
	BOSSFIGHT_API bool IsBeyondYawLimit(const FBFBossLookAtAngles& ToTarget, const FBFBossLookAtLimits& Limits);
	BOSSFIGHT_API FBFBossLookAtAngles DesiredAngles(const FBFBossLookAtAngles& ToTarget, const FBFBossLookAtLimits& Limits);
	BOSSFIGHT_API FBFBossLookAtAngles StepToward(const FBFBossLookAtAngles& Current, const FBFBossLookAtAngles& Desired, float MaxDegreesPerSecond, float DeltaSeconds);
	BOSSFIGHT_API FVector AimPoint(const FVector& PivotLocal, const FBFBossLookAtAngles& Angles, float Distance);
	BOSSFIGHT_API float StepAlpha(float Current, float Target, float BlendSeconds, float DeltaSeconds);
	// The blend time for a step from Current toward Target: BlendOutSeconds when falling, if set, else BlendInSeconds.
	BOSSFIGHT_API float BlendSeconds(float Current, float Target, float BlendInSeconds, float BlendOutSeconds);
	// The weight shown for a linear blend: eased so the head starts and stops moving gently.
	BOSSFIGHT_API float EaseAlpha(float Linear);
	BOSSFIGHT_API TArray<float> SequentialWeights(TConstArrayView<float> Shares);
}
