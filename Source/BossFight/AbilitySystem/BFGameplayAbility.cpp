#include "AbilitySystem/BFGameplayAbility.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFStaminaRules.h"
#include "GameplayEffect.h"

UBFGameplayAbility::UBFGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalOnly;
}

bool UBFGameplayAbility::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	return AreSpentAttributesAboveZero(GetCostGameplayEffect(), ActorInfo);
}

bool UBFGameplayAbility::AreSpentAttributesAboveZero(const UGameplayEffect* Effect, const FGameplayAbilityActorInfo* ActorInfo)
{
	if (!Effect)
	{
		return true;
	}

	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!ASC)
	{
		return false;
	}

	for (const FGameplayModifierInfo& Modifier : Effect->Modifiers)
	{
		if (Modifier.Attribute.IsValid() && !BFStaminaRules::CanSpend(ASC->GetNumericAttribute(Modifier.Attribute)))
		{
			return false;
		}
	}
	return true;
}
