#include "AbilitySystem/BFGuardBreakAbility.h"

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFAbilityTask_PlayMontageWithWindows.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimMontage.h"
#include "BossFight.h"
#include "Engine/World.h"

UBFGuardBreakAbility::UBFGuardBreakAbility()
{
	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(BFGameplayTags::Ability_Player_Reaction_GuardBreak);
	SetAssetTags(AssetTags);
	ActivationOwnedTags.AddTag(BFGameplayTags::State_GuardBreak);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Movement_Sprint);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Guard);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Reaction_GuardHit);
	bBlockedByHitReaction = false;

	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = BFGameplayTags::Event_GuardBreak;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);
}

void UBFGuardBreakAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (UBFAbilitySystemComponent* ASC = Cast<UBFAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
	{
		ASC->ClearInputBuffer();
	}

	const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	UE_LOG(LogBossFight, Log, TEXT("BFGuardBreak activated ability=%s attacker=%s montage=%s frame=%llu time=%.4f"), *GetName(),
		*GetNameSafe(TriggerEventData ? TriggerEventData->Instigator.Get() : nullptr), *GetNameSafe(GuardBreakMontage), GFrameCounter, Avatar ? Avatar->GetWorld()->GetTimeSeconds() : 0.0);

	if (!GuardBreakMontage)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	UBFAbilityTask_PlayMontageWithWindows* MontageTask = UBFAbilityTask_PlayMontageWithWindows::PlayMontageWithWindows(this, NAME_None, GuardBreakMontage);
	// The montage starts its blend out at its end (BlendOutTriggerTime 0), so Guard Break ends at the clip length and the pose
	// blends to the next one after that.
	MontageTask->OnBlendOut.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->ReadyForActivation();
}

void UBFGuardBreakAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsActive())
	{
		const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
		UE_LOG(LogBossFight, Log, TEXT("BFGuardBreak ended ability=%s frame=%llu time=%.4f cancelled=%d"), *GetName(), GFrameCounter, Avatar ? Avatar->GetWorld()->GetTimeSeconds() : 0.0,
			bWasCancelled ? 1 : 0);
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UBFGuardBreakAbility::OnMontageEnded()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
