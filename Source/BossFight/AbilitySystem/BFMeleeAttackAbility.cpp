#include "AbilitySystem/BFMeleeAttackAbility.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "BossFight.h"
#include "Combat/BFAttackRules.h"
#include "Combat/BFDamageRules.h"
#include "Combat/BFHitSweepComponent.h"
#include "Combat/BFWeaponDefinition.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameplayEffect.h"

UBFMeleeAttackAbility::UBFMeleeAttackAbility()
{
	ActivationOwnedTags.AddTag(BFGameplayTags::State_Attack);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Movement_Sprint);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Reaction_HitReact);
	InputBufferBlockingTags.AddTag(BFGameplayTags::State_Attack);
	InputBufferBlockingTags.AddTag(BFGameplayTags::State_Dodge);
	InputBufferBlockingTags.AddTag(BFGameplayTags::State_HitReact);
	InputCancelWindowTag = BFGameplayTags::State_CancelWindow_Attack;
	HitReactionCancelWindowTag = BFGameplayTags::State_CancelWindow_Attack;
	MontageWindowTags.AddTag(BFGameplayTags::State_HitWindow);
	MontageWindowTags.AddTag(BFGameplayTags::State_TurnWindow);
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Attack);
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Dodge);
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Move);
	MontageWindowTags.AddTag(BFGameplayTags::State_InputWindow_Dodge);
}

void UBFMeleeAttackAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	ChainIndex = 0;
	CurrentAttack = nullptr;
	ListenForHits();
	if (!StartAttack(SelectNextAttack()))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	}
}

bool UBFMeleeAttackAbility::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	return IsStaminaCostWaived(ActorInfo) || (Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags)
		&& AreSpentAttributesAboveZero(StaminaCostEffect ? StaminaCostEffect->GetDefaultObject<UGameplayEffect>() : nullptr, ActorInfo));
}

void UBFMeleeAttackAbility::InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputPressed(Handle, ActorInfo, ActivationInfo);

	if (!IsActive())
	{
		return;
	}
	++ChainIndex;
	if (!StartAttack(SelectNextAttack()))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	}
}

void UBFMeleeAttackAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsActive())
	{
		const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
		UE_LOG(LogBossFight, Log, TEXT("BFAttack ended ability=%s attack=%s frame=%llu time=%.4f yaw=%.2f cancelled=%d"), *GetName(), *GetNameSafe(CurrentAttack), GFrameCounter,
			Avatar ? Avatar->GetWorld()->GetTimeSeconds() : 0.0, Avatar ? Avatar->GetActorRotation().Yaw : 0.0, bWasCancelled ? 1 : 0);
		ClearMontageWindowTags();
		StopHitWindow();
	}
	MontageTask = nullptr;
	CurrentAttack = nullptr;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

const UBFWeaponDefinition* UBFMeleeAttackAbility::GetWeaponDefinition() const
{
	return Cast<UBFWeaponDefinition>(GetCurrentSourceObject());
}

UBFHitSweepComponent* UBFMeleeAttackAbility::GetHitSweep() const
{
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	return Avatar ? Avatar->FindComponentByClass<UBFHitSweepComponent>() : nullptr;
}

void UBFMeleeAttackAbility::StopHitWindow() const
{
	if (UBFHitSweepComponent* HitSweep = GetHitSweep())
	{
		HitSweep->StopHitWindow();
	}
}

FGameplayTag UBFMeleeAttackAbility::GetBoundInputTag() const
{
	const FGameplayAbilitySpec* Spec = GetCurrentAbilitySpec();
	if (!Spec)
	{
		return FGameplayTag();
	}
	for (const FGameplayTag& Tag : Spec->GetDynamicSpecSourceTags())
	{
		if (Tag.MatchesTag(BFGameplayTags::InputTag))
		{
			return Tag;
		}
	}
	return FGameplayTag();
}

const UBFAttackDefinition* UBFMeleeAttackAbility::SelectNextAttack() const
{
	const UBFWeaponDefinition* Weapon = GetWeaponDefinition();
	const UBFAttackDefinition* FirstAttack = Weapon ? Weapon->FindFirstAttack(GetBoundInputTag()) : nullptr;
	return BFAttackRules::SelectNextAttack(CurrentAttack, AttackInput, FirstAttack);
}

bool UBFMeleeAttackAbility::StartAttack(const UBFAttackDefinition* Attack)
{
	EndMontageTask();
	ClearMontageWindowTags();
	StopHitWindow();
	CurrentAttack = Attack;
	bAttackerHitStopped = false;

	const AActor* Avatar = GetAvatarActorFromActorInfo();
	UE_LOG(LogBossFight, Log, TEXT("BFAttack started ability=%s attack=%s montage=%s start=%.3f rate=%.3f chain=%d frame=%llu time=%.4f yaw=%.2f"), *GetName(), *GetNameSafe(Attack),
		Attack ? *GetNameSafe(Attack->Montage) : TEXT("None"), Attack ? Attack->MontageStartSeconds : 0.f, Attack ? Attack->PlayRate : 0.f, ChainIndex, GFrameCounter,
		Avatar ? Avatar->GetWorld()->GetTimeSeconds() : 0.0, Avatar ? Avatar->GetActorRotation().Yaw : 0.0);

	if (!Attack || !Attack->Montage)
	{
		return false;
	}

	MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Attack->Montage, Attack->PlayRate, NAME_None, true, 1.f, Attack->MontageStartSeconds, true);
	MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnMontageCompleted);
	MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnMontageInterrupted);
	MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnMontageInterrupted);
	MontageTask->ReadyForActivation();
	OpenMontageWindowsAtStart(*Attack);
	SpendStamina(*Attack);
	return true;
}

void UBFMeleeAttackAbility::SpendStamina(const UBFAttackDefinition& Attack) const
{
	if (IsStaminaCostWaived(CurrentActorInfo))
	{
		UE_LOG(LogBossFight, Log, TEXT("BFAttack stamina cost waived attack=%s frame=%llu"), *GetNameSafe(&Attack), GFrameCounter);
		return;
	}
	if (!StaminaCostEffect)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFAttack stamina cost skipped attack=%s, no cost effect"), *GetNameSafe(&Attack));
		return;
	}
	const FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(StaminaCostEffect, GetAbilityLevel());
	if (!Spec.IsValid())
	{
		return;
	}
	Spec.Data->SetSetByCallerMagnitude(BFGameplayTags::SetByCaller_StaminaCost, -Attack.StaminaCost);
	ApplyGameplayEffectSpecToOwner(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, Spec);
	UE_LOG(LogBossFight, Log, TEXT("BFAttack stamina spent attack=%s cost=%.2f frame=%llu"), *GetNameSafe(&Attack), Attack.StaminaCost, GFrameCounter);
}

void UBFMeleeAttackAbility::EndMontageTask()
{
	if (!MontageTask)
	{
		return;
	}
	MontageTask->OnCompleted.RemoveAll(this);
	MontageTask->OnInterrupted.RemoveAll(this);
	MontageTask->OnCancelled.RemoveAll(this);
	MontageTask->EndTask();
	MontageTask = nullptr;
}

void UBFMeleeAttackAbility::ClearMontageWindowTags() const
{
	if (UBFAbilitySystemComponent* ASC = Cast<UBFAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
	{
		ASC->CloseMontageWindows(MontageWindowTags);
	}
}

void UBFMeleeAttackAbility::OpenMontageWindowsAtStart(const UBFAttackDefinition& Attack) const
{
	UBFAbilitySystemComponent* ASC = Cast<UBFAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	const UAnimInstance* AnimInstance = CurrentActorInfo ? CurrentActorInfo->GetAnimInstance() : nullptr;
	const FAnimMontageInstance* MontageInstance = AnimInstance ? AnimInstance->GetActiveInstanceForMontage(Attack.Montage) : nullptr;
	if (ASC && MontageInstance)
	{
		ASC->OpenMontageWindowsAt(*Attack.Montage, Attack.MontageStartSeconds, MontageInstance->GetInstanceID());
	}
}

void UBFMeleeAttackAbility::ListenForHits()
{
	UAbilityTask_WaitGameplayEvent* HitTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, BFGameplayTags::Event_Hit, nullptr, false, true);
	HitTask->EventReceived.AddDynamic(this, &ThisClass::OnHitEvent);
	HitTask->ReadyForActivation();
}

void UBFMeleeAttackAbility::OnMontageCompleted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UBFMeleeAttackAbility::OnMontageInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UBFMeleeAttackAbility::OnHitEvent(FGameplayEventData Payload)
{
	UE_LOG(LogBossFight, Log, TEXT("BFAttack hit event attack=%s target=%s frame=%llu"), *GetNameSafe(CurrentAttack), *GetNameSafe(Payload.Target.Get()), GFrameCounter);

	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Payload.Target.Get());
	if (!CurrentAttack || !TargetASC)
	{
		return;
	}
	const FHitResult* Hit = Payload.TargetData.Num() > 0 && Payload.TargetData.Get(0) ? Payload.TargetData.Get(0)->GetHitResult() : nullptr;
	const bool bNegated = BFDamageRules::IsDamageNegatedByState(TargetASC->GetOwnedGameplayTags());
	ApplyDamage(*TargetASC, Hit);
	if (bNegated)
	{
		return;
	}
	ExecuteHitStop(*TargetASC);
	if (!bAttackerHitStopped)
	{
		if (UAbilitySystemComponent* OwnASC = GetAbilitySystemComponentFromActorInfo())
		{
			bAttackerHitStopped = true;
			ExecuteHitStop(*OwnASC);
		}
	}
}

void UBFMeleeAttackAbility::ApplyDamage(UAbilitySystemComponent& TargetASC, const FHitResult* Hit) const
{
	UAbilitySystemComponent* OwnASC = GetAbilitySystemComponentFromActorInfo();
	if (!OwnASC || !DamageEffect)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFAttack damage skipped effect=%s"), *GetNameSafe(DamageEffect));
		return;
	}
	FGameplayEffectContextHandle Context = OwnASC->MakeEffectContext();
	Context.AddSourceObject(CurrentAttack);
	if (Hit)
	{
		Context.AddHitResult(*Hit, true);
	}
	const FGameplayEffectSpecHandle Spec = OwnASC->MakeOutgoingSpec(DamageEffect, GetAbilityLevel(), Context);
	if (!Spec.IsValid())
	{
		return;
	}
	Spec.Data->SetSetByCallerMagnitude(BFGameplayTags::SetByCaller_AttackMultiplier, CurrentAttack->AttackMultiplier);
	OwnASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, &TargetASC);
}

void UBFMeleeAttackAbility::ExecuteHitStop(UAbilitySystemComponent& TargetASC) const
{
	FGameplayCueParameters Parameters;
	Parameters.SourceObject = CurrentAttack;
	Parameters.Instigator = GetAvatarActorFromActorInfo();
	Parameters.EffectCauser = GetAvatarActorFromActorInfo();
	TargetASC.ExecuteGameplayCue(BFGameplayTags::GameplayCue_HitStop, Parameters);
}
