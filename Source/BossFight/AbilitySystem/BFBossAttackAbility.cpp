#include "AbilitySystem/BFBossAttackAbility.h"

#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/BFAbilityTask_PlayMontageWithWindows.h"
#include "AbilitySystem/BFAnimNotifyState_HitWindow.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFAnimNotifyState_BossProjectile.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossClawTrailComponent.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "Boss/BFBossLocomotionRules.h"
#include "Boss/BFBossProjectileComponent.h"
#include "BossFight.h"
#include "Character/BFBossCharacter.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFDamageApplication.h"
#include "Combat/BFHitSweepComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

UBFBossAttackAbility::UBFBossAttackAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	ActivationOwnedTags.AddTag(BFGameplayTags::State_Attack);
	ActivationBlockedTags.AddTag(BFGameplayTags::State_Dead);
}

float UBFBossAttackAbility::FindFirstHitWindowStart(const UAnimMontage& Montage)
{
	float Start = -1.f;
	for (const FAnimNotifyEvent& Notify : Montage.Notifies)
	{
		if (Notify.NotifyStateClass && Notify.NotifyStateClass->IsA<UBFAnimNotifyState_HitWindow>() && (Start < 0.f || Notify.GetTriggerTime() < Start))
		{
			Start = Notify.GetTriggerTime();
		}
	}
	return Start;
}

void UBFBossAttackAbility::FindAttackIntervals(const UAnimMontage& Montage, TArray<FFloatInterval>& OutIntervals)
{
	OutIntervals.Reset();
	for (const FAnimNotifyEvent& Notify : Montage.Notifies)
	{
		if (Notify.NotifyStateClass && (Notify.NotifyStateClass->IsA<UBFAnimNotifyState_HitWindow>() || Notify.NotifyStateClass->IsA<UBFAnimNotifyState_BossProjectile>()))
		{
			OutIntervals.Emplace(Notify.GetTriggerTime(), Notify.GetEndTriggerTime());
		}
	}
	OutIntervals.Sort([](const FFloatInterval& A, const FFloatInterval& B) { return A.Min < B.Min; });
}

float UBFBossAttackAbility::FindFirstAttackStart(const UAnimMontage& Montage)
{
	TArray<FFloatInterval> Intervals;
	FindAttackIntervals(Montage, Intervals);
	return Intervals.Num() > 0 ? Intervals[0].Min : -1.f;
}

FFloatInterval UBFBossAttackAbility::FindLinkGap(const UBFBossAttackDefinition& Attack)
{
	const UAnimMontage* Montage = Attack.Montage;
	const int32 From = Attack.HasOptionalLink() && Montage ? Montage->GetSectionIndex(Attack.OptionalLinkFrom) : INDEX_NONE;
	const int32 To = From != INDEX_NONE ? Montage->GetSectionIndex(Attack.OptionalLinkTo) : INDEX_NONE;
	if (To == INDEX_NONE)
	{
		return FFloatInterval();
	}
	float FromStart = 0.f;
	FFloatInterval Gap;
	Montage->GetSectionStartAndEndTime(From, FromStart, Gap.Min);
	Montage->GetSectionStartAndEndTime(To, Gap.Max, FromStart);
	return Gap;
}

void UBFBossAttackAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	CurrentAttack = TriggerEventData ? Cast<UBFBossAttackDefinition>(TriggerEventData->OptionalObject) : nullptr;
	DamagedActors.Reset();
	DamagedWindowSerial = INDEX_NONE;
	const AActor* Target = TriggerEventData ? TriggerEventData->Target.Get() : nullptr;
	if (!CurrentAttack || !CurrentAttack->Montage || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (UBFHitSweepComponent* HitSweep = GetHitSweep())
	{
		const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
		HitSweep->SetBoneShapes(Character ? Character->GetMesh() : nullptr, CurrentAttack->Shapes, CurrentAttack->WindowShapes, CurrentAttack->Shockwave);
		HitSweep->SetSubdivision(CurrentAttack->SweepSubdivisionDistance, CurrentAttack->MaxSweepSubdivisions);
		ActivationWindowSerial = HitSweep->GetHitWindowSerial();
	}

	if (UBFBossProjectileComponent* Projectiles = GetAvatarActorFromActorInfo()->FindComponentByClass<UBFBossProjectileComponent>())
	{
		Projectiles->ResetHitHistory();
	}

	if (const ABFBossCharacter* Boss = Cast<ABFBossCharacter>(GetAvatarActorFromActorInfo()))
	{
		Boss->PrepareHitReaction(*CurrentAttack);
	}

	if (UBFBossClawTrailComponent* ClawTrail = GetAvatarActorFromActorInfo()->FindComponentByClass<UBFBossClawTrailComponent>())
	{
		ClawTrail->BeginAttack(*CurrentAttack);
	}

	UAbilityTask_WaitGameplayEvent* HitTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, BFGameplayTags::Event_Hit, nullptr, false, true);
	HitTask->EventReceived.AddDynamic(this, &ThisClass::OnHitEvent);
	HitTask->ReadyForActivation();

	UBFBossLocomotionComponent* Locomotion = GetLocomotion();
	const float WindowStart = FindFirstAttackStart(*CurrentAttack->Montage);
	const bool bTakeLink = CurrentAttack->HasOptionalLink() && TakesOptionalLink(CurrentAttack->OptionalLinkChance, FMath::FRand());
	float LockAt = -1.f;
	float LockDelay = -1.f;
	if (Locomotion)
	{
		Locomotion->BeginAttackTracking(Target, CurrentAttack->AimYawDegrees, CurrentAttack->TrackingRate, CurrentAttack->HitTrackingRate);
		if (WindowStart >= 0.f)
		{
			// Judged on the montage position, not a world timer, so a hitstop before the lock cannot pull it ahead of the hit window.
			LockAt = BFBossLocomotionRules::FacingLockTime(WindowStart, CurrentAttack->FacingLockLead);
			LockDelay = LockAt / CurrentAttack->PlayRate;
			Locomotion->SetFacingLockPosition(CurrentAttack->Montage, LockAt, CurrentAttack->TrackingStart);
			Locomotion->SetTurnCurve(FBFBossTurnCurve(*CurrentAttack->TrackingCurve.GetRichCurveConst(), CurrentAttack->TrackingStart, LockAt, bTakeLink ? FindLinkGap(*CurrentAttack) : FFloatInterval()),
				CurrentAttack->TrackingEaseSeconds);
			TArray<FFloatInterval> Intervals;
			FindAttackIntervals(*CurrentAttack->Montage, Intervals);
			Locomotion->SetHitTrackingEnd(Intervals.Last().Max, CurrentAttack->HitTrackingEnd);
			Locomotion->BeginDive(CurrentAttack->Dive);
			Locomotion->BeginAims(CurrentAttack->Aims);
		}
	}

	UE_LOG(LogBossFight, Log, TEXT("BFBossAttack started attack=%s montage=%s target=%s window_start=%.3f lock_at=%.3f lock_delay=%.3f yaw=%.2f frame=%llu time=%.4f"), *GetNameSafe(CurrentAttack),
		*GetNameSafe(CurrentAttack->Montage), *GetNameSafe(Target), WindowStart, LockAt, LockDelay, GetAvatarActorFromActorInfo()->GetActorRotation().Yaw, GFrameCounter, GetWorld()->GetTimeSeconds());

	MontageTask = UBFAbilityTask_PlayMontageWithWindows::PlayMontageWithWindows(this, NAME_None, CurrentAttack->Montage, CurrentAttack->PlayRate, NAME_None, true, 1.f, 0.f, true);
	MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnMontageCompleted);
	MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnMontageInterrupted);
	MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnMontageInterrupted);
	MontageTask->ReadyForActivation();

	if (bTakeLink)
	{
		const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
		if (UAnimInstance* AnimInstance = Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr)
		{
			AnimInstance->Montage_SetNextSection(CurrentAttack->OptionalLinkFrom, CurrentAttack->OptionalLinkTo, CurrentAttack->Montage);
		}
	}
	UE_LOG(LogBossFight, Log, TEXT("BFBossAttack optional_link attack=%s taken=%d from=%s to=%s"), *GetNameSafe(CurrentAttack), bTakeLink ? 1 : 0, *CurrentAttack->OptionalLinkFrom.ToString(),
		*CurrentAttack->OptionalLinkTo.ToString());
}

void UBFBossAttackAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsActive())
	{
		if (UBFHitSweepComponent* HitSweep = GetHitSweep())
		{
			HitSweep->StopHitWindow();
		}
		if (UBFBossLocomotionComponent* Locomotion = GetLocomotion())
		{
			Locomotion->EndAttackTracking();
		}
		if (UBFBossProjectileComponent* Projectiles = GetAvatarActorFromActorInfo()->FindComponentByClass<UBFBossProjectileComponent>())
		{
			Projectiles->StopEmitting();
		}
		if (UBFBossClawTrailComponent* ClawTrail = GetAvatarActorFromActorInfo()->FindComponentByClass<UBFBossClawTrailComponent>())
		{
			ClawTrail->EndAttack();
		}
		UE_LOG(LogBossFight, Log, TEXT("BFBossAttack ended attack=%s cancelled=%d frame=%llu time=%.4f"), *GetNameSafe(CurrentAttack), bWasCancelled ? 1 : 0, GFrameCounter, GetWorld()->GetTimeSeconds());
	}
	MontageTask = nullptr;
	CurrentAttack = nullptr;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

UBFHitSweepComponent* UBFBossAttackAbility::GetHitSweep() const
{
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	return Avatar ? Avatar->FindComponentByClass<UBFHitSweepComponent>() : nullptr;
}

UBFBossLocomotionComponent* UBFBossAttackAbility::GetLocomotion() const
{
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	return Avatar ? Avatar->FindComponentByClass<UBFBossLocomotionComponent>() : nullptr;
}

void UBFBossAttackAbility::OnMontageCompleted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UBFBossAttackAbility::OnMontageInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UBFBossAttackAbility::OnHitEvent(FGameplayEventData Payload)
{
	UAbilitySystemComponent* OwnASC = GetAbilitySystemComponentFromActorInfo();
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Payload.Target.Get());
	// The sweep sends hits from inside its window, so its serial names the window this hit belongs to.
	const UBFHitSweepComponent* HitSweep = GetHitSweep();
	const int32 WindowSerial = HitSweep ? HitSweep->GetHitWindowSerial() : 0;
	const int32 WindowIndex = WindowSerial - ActivationWindowSerial - 1;
	const UBFAttackDefinition* HitAttack = CurrentAttack ? CurrentAttack->GetHitAttackForWindow(WindowIndex) : nullptr;
	if (!HitAttack || !OwnASC || !TargetASC)
	{
		UE_LOG(LogBossFight, Log, TEXT("BFBossAttack hit ignored attack=%s target=%s"), *GetNameSafe(CurrentAttack), *GetNameSafe(Payload.Target.Get()));
		return;
	}
	if (WindowSerial != DamagedWindowSerial)
	{
		DamagedActors.Reset();
		DamagedWindowSerial = WindowSerial;
	}
	bool bAlreadyDamaged = false;
	DamagedActors.Add(Payload.Target.Get(), &bAlreadyDamaged);
	if (bAlreadyDamaged)
	{
		UE_LOG(LogBossFight, Log, TEXT("BFBossAttack hit repeated attack=%s target=%s window=%d frame=%llu"), *GetNameSafe(CurrentAttack), *GetNameSafe(Payload.Target.Get()), WindowSerial, GFrameCounter);
		return;
	}
	const FHitResult* Hit = Payload.TargetData.Num() > 0 && Payload.TargetData.Get(0) ? Payload.TargetData.Get(0)->GetHitResult() : nullptr;
	const bool bGuardedFromAnySide = CurrentAttack->Shockwave.bGuardedFromAnySide && Payload.InstigatorTags.HasTagExact(BFGameplayTags::Hit_Shockwave);
	const EBFAttackHitResult Result = BFDamageApplication::ApplyAttackDamage(*OwnASC, *TargetASC, CurrentAttack->DamageEffect, *HitAttack, GetAbilityLevel(), Hit,
		bGuardedFromAnySide);
	UE_LOG(LogBossFight, Log, TEXT("BFBossAttack hit attack=%s target=%s window=%d window_index=%d hit_attack=%s result=%d frame=%llu time=%.4f"), *GetNameSafe(CurrentAttack),
		*GetNameSafe(Payload.Target.Get()), WindowSerial, WindowIndex, *GetNameSafe(HitAttack), static_cast<int32>(Result), GFrameCounter, GetWorld()->GetTimeSeconds());
	if (Result != EBFAttackHitResult::Negated)
	{
		FGameplayCueParameters Parameters;
		Parameters.SourceObject = HitAttack;
		Parameters.Instigator = GetAvatarActorFromActorInfo();
		Parameters.EffectCauser = GetAvatarActorFromActorInfo();
		TargetASC->ExecuteGameplayCue(BFGameplayTags::GameplayCue_HitStop, Parameters);
	}
}
