#pragma once

#include "CoreMinimal.h"

struct FBFBossDeathFallStep
{
	// Of the body above the floor, falling by gravity.
	float Height = 0.f;
	float UpSpeed = 0.f;
	// How far the pose has to be raised to bring its body to that height.
	float Lift = 0.f;
};

namespace BFBossDeathFallRules
{
	// True while every foot is at least AirborneFootHeight above the floor. Without feet nothing is in the air.
	BOSSFIGHT_API bool IsInTheAir(TConstArrayView<float> FootHeights, float AirborneFootHeight);
	// A leap in a clip rises faster than gravity could stop in a short time.
	BOSSFIGHT_API float GetStartUpSpeed(float UpSpeed, float MaxRiseSpeed);
	// Gravity is negative. PoseHeight is where the pose alone has the body.
	BOSSFIGHT_API FBFBossDeathFallStep Advance(float Height, float UpSpeed, float Gravity, float PoseHeight, float DeltaTime);
	// The first poses of a fall are still those of the jump, blending out. They can be higher than the falling body, so no lift alone is no landing.
	BOSSFIGHT_API bool HasLanded(float Lift, bool bPoseInTheAir);
}
