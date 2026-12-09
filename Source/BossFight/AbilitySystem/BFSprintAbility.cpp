#include "AbilitySystem/BFSprintAbility.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "GameplayEffect.h"

UBFSprintAbility::UBFSprintAbility()
{
	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(BFGameplayTags::Ability_Player_Movement_Sprint);
	SetAssetTags(AssetTags);
	ActivationOwnedTags.AddTag(BFGameplayTags::State_Sprint);
	ActivationBlockedTags.AddTag(BFGameplayTags::State_Dodge);
	ActivationBlockedTags.AddTag(BFGameplayTags::State_Attack);
	ActivationBlockedTags.AddTag(BFGameplayTags::State_Guard);
	ActivationBlockedTags.AddTag(BFGameplayTags::State_GuardHit);
	HitReactionCancelWindowTag = BFGameplayTags::State_CancelWindow_Move;
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Reaction_HitReact);
}

bool UBFSprintAbility::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	return IsStaminaCostWaived(ActorInfo) || (Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags)
		&& AreSpentAttributesAboveZero(StaminaDrainEffect ? StaminaDrainEffect->GetDefaultObject<UGameplayEffect>() : nullptr, ActorInfo));
}

void UBFSprintAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (StaminaDrainEffect && !IsStaminaCostWaived(ActorInfo))
	{
		DrainHandle = ApplyGameplayEffectToOwner(Handle, ActorInfo, ActivationInfo, StaminaDrainEffect->GetDefaultObject<UGameplayEffect>(), GetAbilityLevel(Handle, ActorInfo));
	}
}

void UBFSprintAbility::InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo)
{
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

void UBFSprintAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (DrainHandle.IsValid())
	{
		if (UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr)
		{
			ASC->RemoveActiveGameplayEffect(DrainHandle);
		}
		DrainHandle.Invalidate();
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
