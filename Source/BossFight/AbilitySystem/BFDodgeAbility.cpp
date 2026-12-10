#include "AbilitySystem/BFDodgeAbility.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "BossFight.h"
#include "Character/BFPlayerCharacter.h"
#include "Character/BFPlayerMovementRules.h"
#include "Character/BFPlayerMovementSettings.h"
#include "Combat/BFLockOnComponent.h"
#include "Engine/World.h"

UBFDodgeAbility::UBFDodgeAbility()
{
	ActivationOwnedTags.AddTag(BFGameplayTags::State_Dodge);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Movement_Sprint);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Attack);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Dodge_DodgeRoll);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Dodge_Backstep);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Reaction_HitReact);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Guard);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Reaction_GuardHit);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Reaction_GuardBreak);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Recover);
	InputBufferBlockingTags.AddTag(BFGameplayTags::State_Attack);
	InputBufferBlockingTags.AddTag(BFGameplayTags::State_Dodge);
	InputBufferBlockingTags.AddTag(BFGameplayTags::State_HitReact);
	InputBufferBlockingTags.AddTag(BFGameplayTags::State_GuardBreak);
	InputCancelWindowTag = BFGameplayTags::State_CancelWindow_Dodge;
	HitReactionCancelWindowTag = BFGameplayTags::State_CancelWindow_Dodge;
	InputWindowTag = BFGameplayTags::State_InputWindow_Dodge;
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Attack);
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Dodge);
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Move);
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Guard);
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Flask);
	MontageWindowTags.AddTag(BFGameplayTags::State_InputWindow_Dodge);
}

bool UBFDodgeAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	return CanStartFromOwnedTags(ActorInfo) && Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

void UBFDodgeAbility::InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputPressed(Handle, ActorInfo, ActivationInfo);

	UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!IsActive() || !ASC || !CanStartFromOwnedTags(ActorInfo))
	{
		return;
	}
	UE_LOG(LogBossFight, Log, TEXT("BFDodge restart ability=%s frame=%llu"), *GetName(), GFrameCounter);
	EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
	ASC->TryActivateAbility(Handle);
}

bool UBFDodgeAbility::CanStartFromOwnedTags(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!ASC)
	{
		return false;
	}
	FGameplayTagContainer OwnedTags;
	ASC->GetOwnedGameplayTags(OwnedTags);
	return BFPlayerMovementRules::CanStartDodge(OwnedTags, BFGameplayTags::State_Dodge, InputCancelWindowTag);
}

void UBFDodgeAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	UAnimMontage* Montage = Avatar ? PrepareDodge(*Avatar) : DodgeMontage.Get();
	UE_LOG(LogBossFight, Log, TEXT("BFDodge activated ability=%s montage=%s frame=%llu time=%.4f yaw=%.2f"), *GetName(), *GetNameSafe(Montage), GFrameCounter,
		Avatar ? Avatar->GetWorld()->GetTimeSeconds() : 0.0, Avatar ? Avatar->GetActorRotation().Yaw : 0.0);

	if (!Montage)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	ClearMontageWindowTags();
	UAbilityTask_PlayMontageAndWait* MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Montage);
	MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->ReadyForActivation();
	OpenMontageWindowsAtStart(*Montage);
}

void UBFDodgeAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	if (IsActive())
	{
		UE_LOG(LogBossFight, Log, TEXT("BFDodge ended ability=%s frame=%llu time=%.4f cancelled=%d"), *GetName(), GFrameCounter,
			Avatar ? Avatar->GetWorld()->GetTimeSeconds() : 0.0, bWasCancelled ? 1 : 0);
		CloseOwnMontageWindows();
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

UAnimMontage* UBFDodgeAbility::PrepareDodge(AActor& Avatar) const
{
	ABFPlayerCharacter* Player = Cast<ABFPlayerCharacter>(&Avatar);
	if (Player && !LockOnDodgeRollMontages.IsEmpty() && Player->GetLockOn()->IsLockedOn())
	{
		if (UAnimMontage* LockOnMontage = PrepareLockOnDodgeRoll(*Player))
		{
			return LockOnMontage;
		}
	}
	if (bTurnToMoveInput)
	{
		TurnToMoveInput(Avatar);
	}
	return DodgeMontage;
}

UAnimMontage* UBFDodgeAbility::PrepareLockOnDodgeRoll(ABFPlayerCharacter& Player) const
{
	const UBFPlayerMovementSettings* Settings = Player.MovementSettings;
	const AActor* Target = Player.GetLockOn()->GetTarget();
	const FVector InputDirection = Player.GetMoveInputWorldDirection();
	if (!Settings || !Target || InputDirection.IsNearlyZero())
	{
		return nullptr;
	}

	const float TargetYaw = (Target->GetActorLocation() - Player.GetActorLocation()).Rotation().Yaw;
	const float InputYaw = InputDirection.Rotation().Yaw;
	const EBFDodgeRollDirection Direction = BFPlayerMovementRules::SelectLockOnDodgeRollDirection(InputYaw - TargetYaw, Settings->LockOnDodgeRollForwardLimit, Settings->LockOnDodgeRollSideLimit);
	const TObjectPtr<UAnimMontage>* Montage = LockOnDodgeRollMontages.Find(Direction);
	if (!Montage || !*Montage)
	{
		return nullptr;
	}

	Player.TurnDuringDodge(BFPlayerMovementRules::GetLockOnDodgeRollFacingYaw(InputYaw, Direction));
	UE_LOG(LogBossFight, Log, TEXT("BFDodge lock-on roll input=%.2f target=%.2f direction=%s facing=%.2f"), InputYaw, TargetYaw,
		*UEnum::GetValueAsString(Direction), BFPlayerMovementRules::GetLockOnDodgeRollFacingYaw(InputYaw, Direction));
	return *Montage;
}

void UBFDodgeAbility::TurnToMoveInput(AActor& Avatar) const
{
	const ABFPlayerCharacter* Player = Cast<ABFPlayerCharacter>(&Avatar);
	const FVector Direction = Player ? Player->GetMoveInputWorldDirection() : FVector::ZeroVector;
	if (!Direction.IsNearlyZero())
	{
		Avatar.SetActorRotation(Direction.Rotation());
	}
}

void UBFDodgeAbility::ClearMontageWindowTags() const
{
	if (UBFAbilitySystemComponent* ASC = Cast<UBFAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
	{
		ASC->CloseMontageWindows(MontageWindowTags);
	}
}

void UBFDodgeAbility::OpenMontageWindowsAtStart(const UAnimMontage& Montage)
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

void UBFDodgeAbility::CloseOwnMontageWindows()
{
	UBFAbilitySystemComponent* ASC = Cast<UBFAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (ASC && MontageInstanceID != INDEX_NONE)
	{
		ASC->CloseMontageWindows(MontageInstanceID, MontageWindowTags);
	}
	MontageInstanceID = INDEX_NONE;
}

void UBFDodgeAbility::OnMontageEnded()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
