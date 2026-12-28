#include "Boss/BFBossDeathFallRules.h"

namespace BFBossDeathFallRules
{
	bool IsInTheAir(TConstArrayView<float> FootHeights, float AirborneFootHeight)
	{
		return !FootHeights.IsEmpty() && !FootHeights.ContainsByPredicate([AirborneFootHeight](float Height) { return Height < AirborneFootHeight; });
	}

	float GetStartUpSpeed(float UpSpeed, float MaxRiseSpeed)
	{
		return FMath::Min(UpSpeed, MaxRiseSpeed);
	}

	FBFBossDeathFallStep Advance(float Height, float UpSpeed, float Gravity, float PoseHeight, float DeltaTime)
	{
		FBFBossDeathFallStep Step;
		Step.UpSpeed = UpSpeed + Gravity * DeltaTime;
		Step.Height = Height + Step.UpSpeed * DeltaTime;
		Step.Lift = FMath::Max(Step.Height - PoseHeight, 0.f);
		return Step;
	}

	bool HasLanded(float Lift, bool bPoseInTheAir)
	{
		return Lift <= 0.f && !bPoseInTheAir;
	}
}
