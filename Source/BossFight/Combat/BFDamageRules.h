#pragma once

#include "GameplayTagContainer.h"

enum class EBFDamageType : uint8;

enum class EBFHPChange : uint8
{
	None,
	Damaged,
	OutOfHP
};

namespace BFDamageRules
{
	BOSSFIGHT_API float CalculatePhysicalDamage(float AttackPower, float AttackMultiplier, float PhysicalDamageNegation);
	BOSSFIGHT_API float CalculateGuardedPhysicalDamage(float AttackPower, float AttackMultiplier, float PhysicalDamageNegation, float GuardedPhysicalDamageNegation);
	// The same formulas for any damage type: Negation and GuardedNegation are the target's values for that type.
	BOSSFIGHT_API float CalculateDamage(float AttackPower, float AttackMultiplier, float Negation);
	BOSSFIGHT_API float CalculateGuardedDamage(float AttackPower, float AttackMultiplier, float Negation, float GuardedNegation);
	BOSSFIGHT_API float SelectNegation(EBFDamageType Type, float PhysicalNegation, float FireNegation);
	BOSSFIGHT_API EBFDamageType GetDamageType(const FGameplayTagContainer& SpecTags);
	BOSSFIGHT_API bool IsDamageNegatedByState(const FGameplayTagContainer& TargetTags);
	BOSSFIGHT_API EBFHPChange ClassifyHPChange(float OldHP, float NewHP);
	BOSSFIGHT_API EBFHPChange ClassifyGuardedHPChange(float OldHP, float NewHP);
}
