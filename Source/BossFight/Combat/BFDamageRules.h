#pragma once

#include "GameplayTagContainer.h"

enum class EBFHPChange : uint8
{
	None,
	Damaged,
	OutOfHP
};

namespace BFDamageRules
{
	BOSSFIGHT_API float CalculatePhysicalDamage(float AttackPower, float AttackMultiplier, float PhysicalDamageNegation);
	BOSSFIGHT_API bool IsDamageNegatedByState(const FGameplayTagContainer& TargetTags);
	BOSSFIGHT_API EBFHPChange ClassifyHPChange(float OldHP, float NewHP);
}
