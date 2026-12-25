#include "AbilitySystem/BFGuardAbility.h"

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "BossFight.h"
#include "Combat/BFGuardRules.h"
#include "Engine/World.h"
#include "Input/BFInputBufferRules.h"

UBFGuardAbility::UBFGuardAbility()
{
	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(BFGameplayTags::Ability_Player_Guard_Shield);
	SetAssetTags(AssetTags);
	ActivationOwnedTags.AddTag(BFGameplayTags::State_Guard);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Movement_Sprint);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Attack);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Dodge_DodgeRoll);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Dodge_Backstep);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Reaction_HitReact);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Recover);
	GuardCancelWindowActionTags.AddTag(BFGameplayTags::State_Attack);
	GuardCancelWindowActionTags.AddTag(BFGameplayTags::State_Dodge);
	GuardCancelWindowActionTags.AddTag(BFGameplayTags::State_Recovering);
	GuardCancelWindowTag = BFGameplayTags::State_CancelWindow_Guard;
	HitReactionCancelWindowTag = BFGameplayTags::State_CancelWindow_Guard;
}

bool UBFGuardAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!ASC)
	{
		return false;
	}
	FGameplayTagContainer OwnedTags;
	ASC->GetOwnedGameplayTags(OwnedTags);
	if (!BFGuardRules::CanStartGuard(OwnedTags, GuardCancelWindowActionTags, GuardCancelWindowTag))
	{
		return false;
	}
	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

void UBFGuardAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	// Only a press queued in a drink waits for the Flask cancel window, and this guard has just ended that drink.
	UBFAbilitySystemComponent* ASC = Cast<UBFAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (ASC && BFInputBufferRules::IsHeldForCancelWindow(ASC->GetBufferedInput(), BFGameplayTags::InputTag_Flask))
	{
		ASC->ClearInputBuffer();
	}
	const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	UE_LOG(LogBossFight, Log, TEXT("BFGuard raised ability=%s frame=%llu time=%.4f"), *GetName(), GFrameCounter, Avatar ? Avatar->GetWorld()->GetTimeSeconds() : 0.0);
}

void UBFGuardAbility::InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo)
{
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

void UBFGuardAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsActive())
	{
		const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
		UE_LOG(LogBossFight, Log, TEXT("BFGuard lowered ability=%s frame=%llu time=%.4f cancelled=%d"), *GetName(), GFrameCounter, Avatar ? Avatar->GetWorld()->GetTimeSeconds() : 0.0,
			bWasCancelled ? 1 : 0);
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
