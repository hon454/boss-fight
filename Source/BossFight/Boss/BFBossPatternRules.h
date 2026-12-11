#pragma once

#include "CoreMinimal.h"

struct FBFBossPatternRule
{
	FName Name;
	float MinDistance = 0.f;
	float MaxDistance = 0.f;
	float MinAngle = 0.f;
	float MaxAngle = 180.f;
	float Cooldown = 0.f;
	float Weight = 1.f;
	float TargetTagMultiplier = 1.f;
};

struct FBFBossPatternContext
{
	float Distance = 0.f;
	float SignedYaw = 0.f;
	double Now = 0.0;
	TArray<double> LastUsedTimes;
};

struct FBFBossPatternChoice
{
	int32 Index = INDEX_NONE;
	FString Reason;
};

namespace BFBossPatternRules
{
	BOSSFIGHT_API bool IsInRange(const FBFBossPatternRule& Rule, float Distance, float SignedYaw);
	BOSSFIGHT_API bool IsReady(const FBFBossPatternRule& Rule, double LastUsedTime, double Now);
	BOSSFIGHT_API FBFBossPatternChoice SelectPattern(TConstArrayView<FBFBossPatternRule> Rules, const FBFBossPatternContext& Context, FRandomStream& Random);
	BOSSFIGHT_API bool HasEligiblePattern(TConstArrayView<FBFBossPatternRule> Rules, const FBFBossPatternContext& Context);
	BOSSFIGHT_API float RollRecoverSeconds(float MinSeconds, float MaxSeconds, FRandomStream& Random);
}
