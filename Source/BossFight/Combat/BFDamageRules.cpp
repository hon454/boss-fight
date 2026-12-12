#include "Combat/BFDamageRules.h"

#include "AbilitySystem/BFGameplayTags.h"
#include "Combat/BFAttackDefinition.h"

namespace BFDamageRules
{
	float CalculateDamage(float AttackPower, float AttackMultiplier, float Negation)
	{
		return FMath::Max(AttackPower * AttackMultiplier * (1.f - Negation), 0.f);
	}

	float CalculateGuardedDamage(float AttackPower, float AttackMultiplier, float Negation, float GuardedNegation)
	{
		return CalculateDamage(AttackPower, AttackMultiplier, Negation) * FMath::Clamp(1.f - GuardedNegation, 0.f, 1.f);
	}

	float CalculatePhysicalDamage(float AttackPower, float AttackMultiplier, float PhysicalDamageNegation)
	{
		return CalculateDamage(AttackPower, AttackMultiplier, PhysicalDamageNegation);
	}

	float CalculateGuardedPhysicalDamage(float AttackPower, float AttackMultiplier, float PhysicalDamageNegation, float GuardedPhysicalDamageNegation)
	{
		return CalculateGuardedDamage(AttackPower, AttackMultiplier, PhysicalDamageNegation, GuardedPhysicalDamageNegation);
	}

	float SelectNegation(EBFDamageType Type, float PhysicalNegation, float FireNegation)
	{
		return Type == EBFDamageType::Fire ? FireNegation : PhysicalNegation;
	}

	EBFDamageType GetDamageType(const FGameplayTagContainer& SpecTags)
	{
		return SpecTags.HasTagExact(BFGameplayTags::Damage_Fire) ? EBFDamageType::Fire : EBFDamageType::Physical;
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

	EBFHPChange ClassifyGuardedHPChange(float OldHP, float NewHP)
	{
		const EBFHPChange Change = ClassifyHPChange(OldHP, NewHP);
		return Change == EBFHPChange::OutOfHP ? Change : EBFHPChange::None;
	}
}
