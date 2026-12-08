#pragma once

#include "GameplayTagContainer.h"

namespace BFDamageRules
{
	BOSSFIGHT_API float CalculatePhysicalDamage(float AttackPower, float AttackMultiplier, float PhysicalDamageNegation);
	BOSSFIGHT_API bool IsDamageNegatedByState(const FGameplayTagContainer& TargetTags);
}
