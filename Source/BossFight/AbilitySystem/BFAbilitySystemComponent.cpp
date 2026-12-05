#include "AbilitySystem/BFAbilitySystemComponent.h"

#include "AbilitySystem/BFGameplayAbility.h"
#include "BossFight.h"

FGameplayAbilitySpecHandle UBFAbilitySystemComponent::GrantAbility(const FBFAbilityGrant& Grant)
{
	if (!Grant.Ability)
	{
		return FGameplayAbilitySpecHandle();
	}

	FGameplayAbilitySpec Spec(Grant.Ability);
	if (Grant.InputTag.IsValid())
	{
		Spec.GetDynamicSpecSourceTags().AddTag(Grant.InputTag);
	}
	return GiveAbility(Spec);
}

void UBFAbilitySystemComponent::AbilityInputTagPressed(const FGameplayTag& InputTag)
{
	const TArray<FGameplayAbilitySpecHandle> Handles = FindSpecsBoundToInputTag(InputTag);
	UE_LOG(LogBossFight, Log, TEXT("%s: input tag pressed %s, bound abilities %d"), *GetNameSafe(GetOwner()), *InputTag.ToString(), Handles.Num());

	for (const FGameplayAbilitySpecHandle& Handle : Handles)
	{
		FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Handle);
		if (!Spec)
		{
			continue;
		}

		if (Spec->IsActive())
		{
			AbilitySpecInputPressed(*Spec);
		}
		else
		{
			Spec->InputPressed = true;
			TryActivateAbility(Handle);
		}
	}
}

void UBFAbilitySystemComponent::AbilityInputTagReleased(const FGameplayTag& InputTag)
{
	const TArray<FGameplayAbilitySpecHandle> Handles = FindSpecsBoundToInputTag(InputTag);
	UE_LOG(LogBossFight, Log, TEXT("%s: input tag released %s, bound abilities %d"), *GetNameSafe(GetOwner()), *InputTag.ToString(), Handles.Num());

	for (const FGameplayAbilitySpecHandle& Handle : Handles)
	{
		if (FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Handle))
		{
			AbilitySpecInputReleased(*Spec);
		}
	}
}

TArray<FGameplayAbilitySpecHandle> UBFAbilitySystemComponent::FindSpecsBoundToInputTag(const FGameplayTag& InputTag) const
{
	TArray<FGameplayAbilitySpecHandle> Handles;
	if (!InputTag.IsValid())
	{
		return Handles;
	}

	for (const FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (Spec.Ability && Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
		{
			Handles.Add(Spec.Handle);
		}
	}
	return Handles;
}
