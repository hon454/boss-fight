#include "AbilitySystem/BFGameplayAbility.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "BossFight.h"
#include "AbilitySystem/BFStaminaRules.h"
#include "GameplayEffect.h"

UBFGameplayAbility::UBFGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalOnly;
}

bool UBFGameplayAbility::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	return IsStaminaCostWaived(ActorInfo) || AreSpentAttributesAboveZero(GetCostGameplayEffect(), ActorInfo);
}

void UBFGameplayAbility::ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	if (IsStaminaCostWaived(ActorInfo))
	{
		UE_LOG(LogBossFight, Log, TEXT("BFStamina cost waived ability=%s frame=%llu"), *GetName(), GFrameCounter);
		return;
	}
	Super::ApplyCost(Handle, ActorInfo, ActivationInfo);
}

bool UBFGameplayAbility::IsStaminaCostWaived(const FGameplayAbilityActorInfo* ActorInfo)
{
	const UBFAbilitySystemComponent* ASC = ActorInfo ? Cast<UBFAbilitySystemComponent>(ActorInfo->AbilitySystemComponent.Get()) : nullptr;
	return ASC && ASC->IsStaminaCostWaived();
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
