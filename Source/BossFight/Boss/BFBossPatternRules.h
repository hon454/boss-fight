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
	float MinDwell = 0.f;
	float Weight = 1.f;
	float TargetTagMultiplier = 1.f;
};

struct FBFBossPatternContext
{
	float Distance = 0.f;
	float SignedYaw = 0.f;
	double Now = 0.0;
	TArray<double> LastUsedTimes;
	// Seconds the target has stayed in each rule's range, in rule order. A missing entry counts as 0.
	TArray<float> DwellSeconds;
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
	BOSSFIGHT_API bool HasDwelled(const FBFBossPatternRule& Rule, float DwellSeconds);
	// The dwell count after DeltaSeconds: it grows while the target stays in range and starts again from 0 when it leaves.
	BOSSFIGHT_API float AdvanceDwell(float DwellSeconds, bool bInRange, float DeltaSeconds);
	// Why the rule at Index cannot be a candidate now, or an empty string when it can.
	BOSSFIGHT_API FString FindRejection(TConstArrayView<FBFBossPatternRule> Rules, const FBFBossPatternContext& Context, int32 Index);
	BOSSFIGHT_API FBFBossPatternChoice SelectPattern(TConstArrayView<FBFBossPatternRule> Rules, const FBFBossPatternContext& Context, FRandomStream& Random);
	BOSSFIGHT_API bool HasEligiblePattern(TConstArrayView<FBFBossPatternRule> Rules, const FBFBossPatternContext& Context);
	BOSSFIGHT_API float RollRecoverSeconds(float MinSeconds, float MaxSeconds, FRandomStream& Random);
	BOSSFIGHT_API bool RollOptionalLink(float Chance, FRandomStream& Random);
}
