#include "AbilitySystem/BFGuardBreakAbility.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimInstance.h"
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
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Attack);
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Dodge);
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Move);
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Guard);
	MontageWindowTags.AddTag(BFGameplayTags::State_InputWindow_Dodge);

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

	UBFAbilitySystemComponent* ASC = Cast<UBFAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (ASC)
	{
		ASC->ClearInputBuffer();
		ASC->CloseMontageWindows(MontageWindowTags);
	}

	const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	UE_LOG(LogBossFight, Log, TEXT("BFGuardBreak activated ability=%s attacker=%s montage=%s frame=%llu time=%.4f"), *GetName(),
		*GetNameSafe(TriggerEventData ? TriggerEventData->Instigator.Get() : nullptr), *GetNameSafe(GuardBreakMontage), GFrameCounter, Avatar ? Avatar->GetWorld()->GetTimeSeconds() : 0.0);

	if (!GuardBreakMontage)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	UAbilityTask_PlayMontageAndWait* MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, GuardBreakMontage);
	// The montage starts its blend out at its end (BlendOutTriggerTime 0), so Guard Break ends at the clip length and the pose
	// blends to the next one after that.
	MontageTask->OnBlendOut.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->ReadyForActivation();

	const UAnimInstance* AnimInstance = ActorInfo ? ActorInfo->GetAnimInstance() : nullptr;
	const FAnimMontageInstance* MontageInstance = AnimInstance ? AnimInstance->GetActiveInstanceForMontage(GuardBreakMontage) : nullptr;
	MontageInstanceID = MontageInstance ? MontageInstance->GetInstanceID() : INDEX_NONE;
	if (ASC && MontageInstance)
	{
		ASC->OpenMontageWindowsAt(*GuardBreakMontage, 0.f, MontageInstanceID);
	}
}

void UBFGuardBreakAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsActive())
	{
		const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
		UE_LOG(LogBossFight, Log, TEXT("BFGuardBreak ended ability=%s frame=%llu time=%.4f cancelled=%d"), *GetName(), GFrameCounter, Avatar ? Avatar->GetWorld()->GetTimeSeconds() : 0.0,
			bWasCancelled ? 1 : 0);
		CloseOwnMontageWindows();
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UBFGuardBreakAbility::CloseOwnMontageWindows()
{
	UBFAbilitySystemComponent* ASC = Cast<UBFAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (ASC && MontageInstanceID != INDEX_NONE)
	{
		ASC->CloseMontageWindows(MontageInstanceID, MontageWindowTags);
	}
	MontageInstanceID = INDEX_NONE;
}

void UBFGuardBreakAbility::OnMontageEnded()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
