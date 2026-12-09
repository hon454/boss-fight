#include "Combat/BFDamageRules.h"

#include "AbilitySystem/BFGameplayTags.h"

namespace BFDamageRules
{
	float CalculatePhysicalDamage(float AttackPower, float AttackMultiplier, float PhysicalDamageNegation)
	{
		return FMath::Max(AttackPower * AttackMultiplier * (1.f - PhysicalDamageNegation), 0.f);
	}

	bool IsDamageNegatedByState(const FGameplayTagContainer& TargetTags)
	{
		return TargetTags.HasTag(BFGameplayTags::State_IFrames);
	}

	EBFHPChange ClassifyHPChange(float OldHP, float NewHP)
	{
		if (OldHP <= 0.f || NewHP >= OldHP)
		{
			return EBFHPChange::None;
		}
		return NewHP <= 0.f ? EBFHPChange::OutOfHP : EBFHPChange::Damaged;
	}
}
