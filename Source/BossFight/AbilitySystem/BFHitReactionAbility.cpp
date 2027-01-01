#include "AbilitySystem/BFHitReactionAbility.h"

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFAbilityTask_PlayMontageWithWindows.h"
#include "AbilitySystem/BFGameplayTags.h"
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

	if (UBFAbilitySystemComponent* ASC = Cast<UBFAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
	{
		ASC->ClearInputBuffer();
	}

	AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	const AActor* Attacker = TriggerEventData ? TriggerEventData->Instigator.Get() : nullptr;
	const EBFHitDirection HitDirection = Avatar ? SelectDirection(*Avatar, Attacker) : EBFHitDirection::Front;
	const FBFHitGradeReaction Reaction = BFHitReactionRules::SelectGradeReaction(
		BFHitReactionRules::GetHitGrade(TriggerEventData ? TriggerEventData->ContextHandle.GetSourceObject() : nullptr), HitDirection);
	LastHitGrade = Reaction.Grade;
	if (Reaction.bTurnToAttacker && Avatar && Attacker)
	{
		const float Yaw = BFHitReactionRules::GetYawToward(Avatar->GetActorLocation(), Attacker->GetActorLocation(), Avatar->GetActorRotation().Yaw);
		Avatar->SetActorRotation(FRotator(0.f, Yaw, 0.f));
		if (ABFPlayerCharacter* Player = Cast<ABFPlayerCharacter>(Avatar))
		{
			Player->ForgetLockOnFacingLag();
		}
	}
	UAnimMontage* Montage = FindMontage(Reaction.Grade, Reaction.Direction);
	UE_LOG(LogBossFight, Log, TEXT("BFHitReact activated ability=%s attacker=%s grade=%s hit_direction=%s direction=%s turned=%d yaw=%.2f montage=%s damage=%.2f frame=%llu time=%.4f"),
		*GetName(), *GetNameSafe(Attacker), *UEnum::GetValueAsString(Reaction.Grade), *UEnum::GetValueAsString(HitDirection), *UEnum::GetValueAsString(Reaction.Direction),
		Reaction.bTurnToAttacker && Avatar && Attacker ? 1 : 0, Avatar ? Avatar->GetActorRotation().Yaw : 0.f, *GetNameSafe(Montage),
		TriggerEventData ? TriggerEventData->EventMagnitude : 0.f, GFrameCounter, Avatar ? Avatar->GetWorld()->GetTimeSeconds() : 0.0);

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

void UBFHitReactionAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsActive())
	{
		const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
		UE_LOG(LogBossFight, Log, TEXT("BFHitReact ended ability=%s frame=%llu time=%.4f cancelled=%d"), *GetName(), GFrameCounter,
			Avatar ? Avatar->GetWorld()->GetTimeSeconds() : 0.0, bWasCancelled ? 1 : 0);
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

UAnimMontage* UBFHitReactionAbility::FindMontage(EBFHitGrade Grade, EBFHitDirection Direction) const
{
	switch (Grade)
	{
	case EBFHitGrade::SmallBlow:
		return SmallBlowMontage;
	case EBFHitGrade::LargeBlow:
	{
		const TObjectPtr<UAnimMontage>* Found = LargeBlowMontages.Find(Direction);
		return Found ? Found->Get() : nullptr;
	}
	case EBFHitGrade::Faceplant:
		return FaceplantMontage;
	default:
	{
		const TObjectPtr<UAnimMontage>* Found = HitReactionMontages.Find(Direction);
		return Found ? Found->Get() : nullptr;
	}
	}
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

void UBFHitReactionAbility::OnMontageEnded()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
