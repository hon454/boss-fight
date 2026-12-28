#pragma once

#include "CoreMinimal.h"

struct FBFBossWoundStage;

namespace BFBossWoundRules
{
	// The worst of the stages the HP is below. 0 when it is below none, or without a max HP.
	BOSSFIGHT_API float FindWounds(TConstArrayView<FBFBossWoundStage> Stages, float HP, float MaxHP);
}
