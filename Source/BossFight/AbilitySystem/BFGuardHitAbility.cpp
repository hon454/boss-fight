#include "AbilitySystem/BFGuardHitAbility.h"

#include "AbilitySystem/BFAbilityTask_PlayMontageWithWindows.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimMontage.h"
#include "BossFight.h"
#include "Combat/BFGuardRules.h"
#include "Engine/World.h"

UBFGuardHitAbility::UBFGuardHitAbility()
{
	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(BFGameplayTags::Ability_Player_Reaction_GuardHit);
	SetAssetTags(AssetTags);
	ActivationOwnedTags.AddTag(BFGameplayTags::State_GuardHit);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Movement_Sprint);
	bRetriggerInstancedAbility = true;
	bBlockedByHitReaction = false;

	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = BFGameplayTags::Event_GuardHit;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);
}

void UBFGuardHitAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const UBFAttackDefinition* Attack = TriggerEventData ? Cast<UBFAttackDefinition>(TriggerEventData->OptionalObject.Get()) : nullptr;
	LastGuardHitSize = Attack ? BFGuardRules::SelectGuardHitSize(Attack->HitGrade, Attack->GuardHitSize) : EBFGuardHitSize::Small;
	const TObjectPtr<UAnimMontage>* Found = GuardHitMontages.Find(LastGuardHitSize);
	UAnimMontage* Montage = Found ? Found->Get() : nullptr;
	const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	UE_LOG(LogBossFight, Log, TEXT("BFGuardHit activated ability=%s attacker=%s grade=%s size=%s montage=%s frame=%llu time=%.4f"), *GetName(),
		*GetNameSafe(TriggerEventData ? TriggerEventData->Instigator.Get() : nullptr), Attack ? *UEnum::GetValueAsString(Attack->HitGrade) : TEXT("none"),
		*UEnum::GetValueAsString(LastGuardHitSize), *GetNameSafe(Montage), GFrameCounter,
		Avatar ? Avatar->GetWorld()->GetTimeSeconds() : 0.0);

	if (!Montage)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	UBFAbilityTask_PlayMontageWithWindows* MontageTask = UBFAbilityTask_PlayMontageWithWindows::PlayMontageWithWindows(this, NAME_None, Montage);
	MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->ReadyForActivation();
}

void UBFGuardHitAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsActive())
	{
		const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
		UE_LOG(LogBossFight, Log, TEXT("BFGuardHit ended ability=%s frame=%llu time=%.4f cancelled=%d"), *GetName(), GFrameCounter, Avatar ? Avatar->GetWorld()->GetTimeSeconds() : 0.0,
			bWasCancelled ? 1 : 0);
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UBFGuardHitAbility::OnMontageEnded()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
