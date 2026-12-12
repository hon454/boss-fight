#include "Boss/BFBossAttackPhaseRules.h"

namespace BFBossAttackPhaseRules
{
	FBFBossAttackPhases Measure(TConstArrayView<FFloatInterval> AttackIntervals, float FollowThroughEnd, float Rate)
	{
		FBFBossAttackPhases Phases;
		if (AttackIntervals.IsEmpty() || Rate <= 0.f)
		{
			return Phases;
		}
		float FirstStart = AttackIntervals[0].Min;
		float LastEnd = AttackIntervals[0].Max;
		for (const FFloatInterval& Interval : AttackIntervals)
		{
			FirstStart = FMath::Min(FirstStart, Interval.Min);
			LastEnd = FMath::Max(LastEnd, Interval.Max);
		}
		Phases.bHasAttack = true;
		Phases.Windup = FirstStart / Rate;
		Phases.FollowThrough = (FollowThroughEnd - LastEnd) / Rate;
		return Phases;
	}

	bool MeetsMinimums(const FBFBossAttackPhases& Phases, float MinWindup, float MinFollowThrough)
	{
		return Phases.bHasAttack && Phases.Windup >= MinWindup && Phases.FollowThrough >= MinFollowThrough;
	}
}
