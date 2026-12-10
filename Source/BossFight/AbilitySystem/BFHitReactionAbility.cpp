#include "AbilitySystem/BFHitReactionAbility.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "BossFight.h"
#include "Character/BFDamageReactionSettings.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFHitReactionRules.h"
#include "Engine/World.h"

UBFHitReactionAbility::UBFHitReactionAbility()
{
	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(BFGameplayTags::Ability_Player_Reaction_HitReact);
	SetAssetTags(AssetTags);
	ActivationOwnedTags.AddTag(BFGameplayTags::State_HitReact);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Attack);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Dodge_DodgeRoll);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Dodge_Backstep);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Movement_Sprint);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Guard);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Reaction_GuardHit);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Reaction_GuardBreak);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Recover);
	bRetriggerInstancedAbility = true;
	bBlockedByHitReaction = false;
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Attack);
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Dodge);
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Move);
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Guard);
	MontageWindowTags.AddTag(BFGameplayTags::State_InputWindow_Dodge);

	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = BFGameplayTags::Event_Damaged;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);
}

void UBFHitReactionAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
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
	const AActor* Attacker = TriggerEventData ? TriggerEventData->Instigator.Get() : nullptr;
	LastHitDirection = Avatar ? SelectDirection(*Avatar, Attacker) : EBFHitDirection::Front;
	const TObjectPtr<UAnimMontage>* Found = HitReactionMontages.Find(LastHitDirection);
	UAnimMontage* Montage = Found ? Found->Get() : nullptr;
	UE_LOG(LogBossFight, Log, TEXT("BFHitReact activated ability=%s attacker=%s direction=%s montage=%s damage=%.2f frame=%llu time=%.4f"), *GetName(), *GetNameSafe(Attacker),
		*UEnum::GetValueAsString(LastHitDirection), *GetNameSafe(Montage), TriggerEventData ? TriggerEventData->EventMagnitude : 0.f, GFrameCounter,
		Avatar ? Avatar->GetWorld()->GetTimeSeconds() : 0.0);

	if (!Montage)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	UAbilityTask_PlayMontageAndWait* MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Montage);
	MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->ReadyForActivation();
	OpenMontageWindowsAtStart(*Montage);
}

void UBFHitReactionAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsActive())
	{
		const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
		UE_LOG(LogBossFight, Log, TEXT("BFHitReact ended ability=%s frame=%llu time=%.4f cancelled=%d"), *GetName(), GFrameCounter,
			Avatar ? Avatar->GetWorld()->GetTimeSeconds() : 0.0, bWasCancelled ? 1 : 0);
		CloseOwnMontageWindows();
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

EBFHitDirection UBFHitReactionAbility::SelectDirection(const AActor& Avatar, const AActor* Attacker) const
{
	const ABFPlayerCharacter* Player = Cast<ABFPlayerCharacter>(&Avatar);
	const UBFDamageReactionSettings* Settings = Player ? Player->DamageReactionSettings.Get() : nullptr;
	if (!Attacker || !Settings)
	{
		return EBFHitDirection::Front;
	}
	const float Angle = BFHitReactionRules::GetHitFromAngle(Avatar.GetActorLocation(), Avatar.GetActorRotation().Yaw, Attacker->GetActorLocation());
	const EBFHitDirection Direction = BFHitReactionRules::SelectHitDirection(Angle, Settings->HitDirectionFrontLimit, Settings->HitDirectionBackLimit);
	UE_LOG(LogBossFight, Log, TEXT("BFHitReact direction angle=%.2f front_limit=%.2f back_limit=%.2f direction=%s"), Angle, Settings->HitDirectionFrontLimit,
		Settings->HitDirectionBackLimit, *UEnum::GetValueAsString(Direction));
	return Direction;
}

void UBFHitReactionAbility::OpenMontageWindowsAtStart(const UAnimMontage& Montage)
{
	UBFAbilitySystemComponent* ASC = Cast<UBFAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	const UAnimInstance* AnimInstance = CurrentActorInfo ? CurrentActorInfo->GetAnimInstance() : nullptr;
	const FAnimMontageInstance* MontageInstance = AnimInstance ? AnimInstance->GetActiveInstanceForMontage(&Montage) : nullptr;
	MontageInstanceID = MontageInstance ? MontageInstance->GetInstanceID() : INDEX_NONE;
	if (ASC && MontageInstance)
	{
		ASC->OpenMontageWindowsAt(Montage, 0.f, MontageInstanceID);
	}
}

void UBFHitReactionAbility::CloseOwnMontageWindows()
{
	UBFAbilitySystemComponent* ASC = Cast<UBFAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (ASC && MontageInstanceID != INDEX_NONE)
	{
		ASC->CloseMontageWindows(MontageInstanceID, MontageWindowTags);
	}
	MontageInstanceID = INDEX_NONE;
}

void UBFHitReactionAbility::OnMontageEnded()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
