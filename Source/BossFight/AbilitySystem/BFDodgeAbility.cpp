#include "AbilitySystem/BFDodgeAbility.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimMontage.h"
#include "BossFight.h"
#include "Character/BFPlayerCharacter.h"
#include "Engine/World.h"

UBFDodgeAbility::UBFDodgeAbility()
{
	ActivationOwnedTags.AddTag(BFGameplayTags::State_Dodge);
	ActivationBlockedTags.AddTag(BFGameplayTags::State_Dodge);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Movement_Sprint);
}

void UBFDodgeAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	if (Avatar && bTurnToMoveInput)
	{
		TurnToMoveInput(*Avatar);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFDodge activated ability=%s frame=%llu time=%.4f yaw=%.2f"), *GetName(), GFrameCounter,
		Avatar ? Avatar->GetWorld()->GetTimeSeconds() : 0.0, Avatar ? Avatar->GetActorRotation().Yaw : 0.0);

	if (!DodgeMontage)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	UAbilityTask_PlayMontageAndWait* MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, DodgeMontage);
	MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnMontageEnded);
	MontageTask->ReadyForActivation();
}

void UBFDodgeAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	if (IsActive())
	{
		UE_LOG(LogBossFight, Log, TEXT("BFDodge ended ability=%s frame=%llu time=%.4f cancelled=%d"), *GetName(), GFrameCounter,
			Avatar ? Avatar->GetWorld()->GetTimeSeconds() : 0.0, bWasCancelled ? 1 : 0);
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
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

void UBFDodgeAbility::OnMontageEnded()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
