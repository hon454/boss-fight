#pragma once

#include "CoreMinimal.h"

// Windup and follow-through of a boss attack in real seconds (docs/game-rules.md "선딜레이 규칙").
struct FBFBossAttackPhases
{
	bool bHasAttack = false;
	// From the start of the montage to the first moment the attack can hit.
	float Windup = 0.f;
	// From the end of the last hit to the end of the follow-through pose.
	float FollowThrough = 0.f;
};

namespace BFBossAttackPhaseRules
{
	// AttackIntervals and FollowThroughEnd are in montage seconds; Rate is the montage's rate scale times the attack's play rate.
	BOSSFIGHT_API FBFBossAttackPhases Measure(TConstArrayView<FFloatInterval> AttackIntervals, float FollowThroughEnd, float Rate);
	BOSSFIGHT_API bool MeetsMinimums(const FBFBossAttackPhases& Phases, float MinWindup, float MinFollowThrough);
}
