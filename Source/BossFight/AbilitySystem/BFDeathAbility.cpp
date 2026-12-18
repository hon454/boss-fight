#include "AbilitySystem/BFDeathAbility.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "AnimNotifies/AnimNotify_PlayMontageNotify.h"
#include "BossFight.h"
#include "Character/BFDamageReactionSettings.h"
#include "Character/BFPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Player/BFFightFlowSubsystem.h"
#include "TimerManager.h"

UBFDeathAbility::UBFDeathAbility()
{
	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(BFGameplayTags::Ability_Player_Reaction_Death);
	SetAssetTags(AssetTags);
	ActivationOwnedTags.AddTag(BFGameplayTags::State_Dead);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Attack);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Dodge_DodgeRoll);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Dodge_Backstep);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Movement_Sprint);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Reaction_HitReact);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Guard);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Reaction_GuardHit);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Reaction_GuardBreak);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Recover);
	bBlockedByHitReaction = false;

	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = BFGameplayTags::Event_Death;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);
}

void UBFDeathAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (UBFAbilitySystemComponent* ASC = Cast<UBFAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
	{
		ASC->ClearInputBuffer();
		ASC->CloseAllMontageWindows();
	}

	ActivatedAt = GetWorldSeconds();
	bRested = false;
	bDissolving = false;
	UE_LOG(LogBossFight, Log, TEXT("BFDeath activated ability=%s attacker=%s montage=%s frame=%llu time=%.4f"), *GetName(),
		*GetNameSafe(TriggerEventData ? TriggerEventData->Instigator.Get() : nullptr), *GetNameSafe(DeathMontage), GFrameCounter, ActivatedAt);

	const ABFPlayerCharacter* Player = Cast<ABFPlayerCharacter>(GetAvatarActorFromActorInfo());
	const UBFDamageReactionSettings* Settings = Player ? Player->DamageReactionSettings.Get() : nullptr;
	const TOptional<float> RestPosition = FindRestMontagePosition();
	const float PlayRate = DeathMontage ? DeathMontage->RateScale : 1.f;
	Sequence = BFDeathRules::MakeDeathSequence(BFDeathRules::GetRestSeconds(RestPosition.Get(0.f), PlayRate), Settings ? Settings->LieSeconds : 0.f,
		Settings ? Settings->DissolveSeconds : 0.f, Settings ? Settings->RespawnWaitSeconds : 0.f);
	UE_LOG(LogBossFight, Log, TEXT("BFDeath sequence rest_position=%.4f play_rate=%.4f rest=%.4f dissolve_start=%.4f dissolve_end=%.4f respawn=%.4f settings=%s"),
		RestPosition.Get(-1.f), PlayRate, Sequence.RestSeconds, Sequence.DissolveStartSeconds, Sequence.DissolveEndSeconds, Sequence.RespawnSeconds, *GetNameSafe(Settings));

	// The death cry replaces the hit sound of the killing blow. The knees and the body hitting the floor sound from notifies on the montage.
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		FGameplayCueParameters CueParameters;
		CueParameters.Instigator = TriggerEventData ? const_cast<AActor*>(TriggerEventData->Instigator.Get()) : nullptr;
		ASC->ExecuteGameplayCue(BFGameplayTags::GameplayCue_Player_Death, CueParameters);
	}

	UAnimInstance* AnimInstance = ActorInfo ? ActorInfo->GetAnimInstance() : nullptr;
	if (DeathMontage)
	{
		UAbilityTask_PlayMontageAndWait* MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, DeathMontage);
		MontageTask->ReadyForActivation();
	}

	if (DeathMontage && RestPosition.IsSet() && AnimInstance && AnimInstance->Montage_IsPlaying(DeathMontage))
	{
		AnimInstance->OnPlayMontageNotifyBegin.AddDynamic(this, &ThisClass::OnMontageNotifyBegin);
		BoundAnimInstance = AnimInstance;
	}
	else
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFDeath has no rest notify to wait for montage=%s notify=%s found=%d anim=%s; the body counts as resting now"),
			*GetNameSafe(DeathMontage), *RestNotifyName.ToString(), RestPosition.IsSet() ? 1 : 0, *GetNameSafe(AnimInstance));
		StartRestSequence(TEXT("fallback"));
	}
}

void UBFDeathAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsActive())
	{
		UnbindMontageNotify();
		if (const UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(DissolveTimer);
		}
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->RemoveGameplayCue(BFGameplayTags::GameplayCue_Player_Death_Dissolve);
		}
		UE_LOG(LogBossFight, Log, TEXT("BFDeath ended ability=%s frame=%llu time=%.4f cancelled=%d rested=%d dissolving=%d"), *GetName(), GFrameCounter, GetWorldSeconds(),
			bWasCancelled ? 1 : 0, bRested ? 1 : 0, bDissolving ? 1 : 0);
		bRested = false;
		bDissolving = false;
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UBFDeathAbility::OnMontageNotifyBegin(FName NotifyName, const FBranchingPointNotifyPayload& Payload)
{
	if (NotifyName == RestNotifyName && Payload.SequenceAsset == DeathMontage)
	{
		StartRestSequence(TEXT("notify"));
	}
}

TOptional<float> UBFDeathAbility::FindRestMontagePosition() const
{
	if (!DeathMontage || RestNotifyName.IsNone())
	{
		return {};
	}
	for (const FAnimNotifyEvent& Event : DeathMontage->Notifies)
	{
		const UAnimNotify_PlayMontageNotify* Notify = Cast<UAnimNotify_PlayMontageNotify>(Event.Notify);
		if (Notify && FName(Notify->GetNotifyName()) == RestNotifyName)
		{
			return Event.GetTriggerTime();
		}
	}
	return {};
}

void UBFDeathAbility::StartRestSequence(const TCHAR* Trigger)
{
	if (bRested || !IsActive())
	{
		return;
	}
	bRested = true;
	UnbindMontageNotify();

	const UAnimInstance* AnimInstance = GetActorInfo().GetAnimInstance();
	const float MontagePosition = AnimInstance && DeathMontage ? AnimInstance->Montage_GetPosition(DeathMontage) : -1.f;
	const double Now = GetWorldSeconds();
	UE_LOG(LogBossFight, Log, TEXT("BFDeath rest trigger=%s montage_position=%.4f since_death=%.4f time=%.4f frame=%llu"), Trigger, MontagePosition, Now - ActivatedAt, Now, GFrameCounter);

	const float DissolveDelay = Sequence.DissolveStartSeconds - Sequence.RestSeconds;
	if (DissolveDelay > UE_KINDA_SMALL_NUMBER)
	{
		GetWorld()->GetTimerManager().SetTimer(DissolveTimer, FTimerDelegate::CreateUObject(this, &ThisClass::StartDissolve), DissolveDelay, false);
	}
	else
	{
		StartDissolve();
	}

	ABFPlayerCharacter* Player = Cast<ABFPlayerCharacter>(GetAvatarActorFromActorInfo());
	UBFFightFlowSubsystem* FightFlow = GetWorld()->GetSubsystem<UBFFightFlowSubsystem>();
	if (Player && FightFlow)
	{
		FightFlow->HandlePlayerDeathRested(*Player, Sequence.RespawnSeconds - Sequence.RestSeconds);
	}
	else if (Player)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFDeath has no fight flow in world=%s; the player does not stand up"), *GetNameSafe(GetWorld()));
	}
}

void UBFDeathAbility::StartDissolve()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!IsActive() || !ASC)
	{
		return;
	}
	bDissolving = true;
	FGameplayCueParameters Parameters;
	Parameters.RawMagnitude = Sequence.DissolveEndSeconds - Sequence.DissolveStartSeconds;
	Parameters.SourceObject = this;
	const double Now = GetWorldSeconds();
	UE_LOG(LogBossFight, Log, TEXT("BFDeath dissolve cue added seconds=%.4f since_death=%.4f time=%.4f frame=%llu"), Parameters.RawMagnitude, Now - ActivatedAt, Now, GFrameCounter);
	ASC->AddGameplayCue(BFGameplayTags::GameplayCue_Player_Death_Dissolve, Parameters);
}

void UBFDeathAbility::UnbindMontageNotify()
{
	if (UAnimInstance* AnimInstance = BoundAnimInstance.Get())
	{
		AnimInstance->OnPlayMontageNotifyBegin.RemoveDynamic(this, &ThisClass::OnMontageNotifyBegin);
	}
	BoundAnimInstance.Reset();
}

double UBFDeathAbility::GetWorldSeconds() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0;
}
