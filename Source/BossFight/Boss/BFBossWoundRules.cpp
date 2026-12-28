#include "Boss/BFBossWoundRules.h"

#include "Boss/BFBossWoundSettings.h"

float BFBossWoundRules::FindWounds(TConstArrayView<FBFBossWoundStage> Stages, float HP, float MaxHP)
{
	float Wounds = 0.f;
	for (const FBFBossWoundStage& Stage : Stages)
	{
		if (MaxHP > 0.f && HP < MaxHP * Stage.HPFraction)
		{
			Wounds = FMath::Max(Wounds, Stage.Wounds);
		}
	}
	return Wounds;
}
