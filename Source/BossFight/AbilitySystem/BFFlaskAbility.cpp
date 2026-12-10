#include "AbilitySystem/BFFlaskAbility.h"

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFFlaskRules.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "Animation/AnimInstance.h"
#include "AnimNotifies/AnimNotify_PlayMontageNotify.h"
#include "BossFight.h"
#include "Engine/World.h"
#include "GameplayEffect.h"

UBFFlaskAbility::UBFFlaskAbility()
{
	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(BFGameplayTags::Ability_Player_Recover_Flask);
	SetAssetTags(AssetTags);
	ActivationOwnedTags.AddTag(BFGameplayTags::State_Recovering);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Movement_Sprint);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Attack);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Dodge_DodgeRoll);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Dodge_Backstep);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Guard);
	CancelAbilitiesWithTag.AddTag(BFGameplayTags::Ability_Player_Reaction_HitReact);
	InputBufferBlockingTags.AddTag(BFGameplayTags::State_Attack);
	InputBufferBlockingTags.AddTag(BFGameplayTags::State_Dodge);
	InputBufferBlockingTags.AddTag(BFGameplayTags::State_HitReact);
	InputBufferBlockingTags.AddTag(BFGameplayTags::State_GuardHit);
	InputBufferBlockingTags.AddTag(BFGameplayTags::State_GuardBreak);
	InputBufferBlockingTags.AddTag(BFGameplayTags::State_Recovering);
	InputCancelWindowTag = BFGameplayTags::State_CancelWindow_Flask;
	FlaskCancelWindowActionTags.AddTag(BFGameplayTags::State_Attack);
	FlaskCancelWindowActionTags.AddTag(BFGameplayTags::State_Dodge);
	FlaskCancelWindowActionTags.AddTag(BFGameplayTags::State_GuardHit);
	MontageWindowTags.AddTag(BFGameplayTags::State_WeaponHidden);
	MontageWindowTags.AddTag(BFGameplayTags::State_FlaskVisible);
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Flask);
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Attack);
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Guard);
	MontageWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Move);
	ChainBlendIn.BlendMode = EMontageBlendMode::Inertialization;
	ChainBlendIn.Blend.BlendTime = 0.2f;
	CancelBlendOut.BlendTime = 0.5f;
	CancelBlendOut.BlendOption = EAlphaBlendOption::HermiteCubic;
}

bool UBFFlaskAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!ASC)
	{
		return false;
	}
	FGameplayTagContainer OwnedTags;
	ASC->GetOwnedGameplayTags(OwnedTags);
	if (!BFFlaskRules::CanStartFlask(OwnedTags, FlaskCancelWindowActionTags, InputCancelWindowTag))
	{
		return false;
	}
	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

bool UBFFlaskAbility::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	return ASC && BFFlaskRules::HasCharge(ASC->GetNumericAttribute(UBFPlayerAttributeSet::GetFlaskChargesAttribute()));
}

void UBFFlaskAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	DrinkCount = 0;
	bHealedThisDrink = false;
	bChainQueued = false;
	if (UBFAbilitySystemComponent* ASC = Cast<UBFAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
	{
		ASC->CloseMontageWindows(MontageWindowTags);
		ChainWindowHandle = ASC->RegisterGameplayTagEvent(InputCancelWindowTag, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &ThisClass::OnChainWindowChanged);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFFlask activated ability=%s montage=%s charges=%.0f frame=%llu time=%.4f"), *GetName(), *GetNameSafe(FlaskMontage), GetFlaskCharges(), GFrameCounter,
		GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
	if (!PlayDrink(0.f, nullptr))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	}
}

void UBFFlaskAbility::InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputPressed(Handle, ActorInfo, ActivationInfo);

	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!IsActive() || !ASC)
	{
		return;
	}
	FGameplayTagContainer OwnedTags;
	ASC->GetOwnedGameplayTags(OwnedTags);
	const TOptional<float> HealPosition = FindHealMontagePosition();
	if (!HealPosition.IsSet() || !BFFlaskRules::CanChainDrink(OwnedTags, InputCancelWindowTag, GetFlaskCharges()))
	{
		UE_LOG(LogBossFight, Log, TEXT("BFFlask chain refused ability=%s window=%d charges=%.0f frame=%llu"), *GetName(), OwnedTags.HasTagExact(InputCancelWindowTag) ? 1 : 0,
			GetFlaskCharges(), GFrameCounter);
		return;
	}
	if (!bChainQueued)
	{
		bChainQueued = true;
		UE_LOG(LogBossFight, Log, TEXT("BFFlask chain queued ability=%s frame=%llu time=%.4f"), *GetName(), GFrameCounter, GetWorld()->GetTimeSeconds());
	}
}

void UBFFlaskAbility::OnChainWindowChanged(const FGameplayTag Tag, int32 NewCount)
{
	if (NewCount > 0 || !bChainQueued || !IsActive())
	{
		return;
	}
	bChainQueued = false;
	const TOptional<float> HealPosition = FindHealMontagePosition();
	if (!HealPosition.IsSet() || !BFFlaskRules::HasCharge(GetFlaskCharges()))
	{
		return;
	}
	UE_LOG(LogBossFight, Log, TEXT("BFFlask chain ability=%s from=%.4f frame=%llu time=%.4f"), *GetName(), HealPosition.GetValue(), GFrameCounter, GetWorld()->GetTimeSeconds());
	bHealedThisDrink = false;
	if (PlayDrink(HealPosition.GetValue(), &ChainBlendIn))
	{
		Heal(TEXT("chain"));
	}
}

bool UBFFlaskAbility::PlayDrink(float StartPosition, const FMontageBlendSettings* BlendIn)
{
	UAnimInstance* AnimInstance = CurrentActorInfo ? CurrentActorInfo->GetAnimInstance() : nullptr;
	UBFAbilitySystemComponent* ASC = Cast<UBFAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (!FlaskMontage || !AnimInstance || !ASC)
	{
		return false;
	}

	CloseOwnMontageWindows();
	++MontageGeneration;
	const float Length = BlendIn ? AnimInstance->Montage_PlayWithBlendSettings(FlaskMontage, *BlendIn, 1.f, EMontagePlayReturnType::MontageLength, StartPosition)
		: AnimInstance->Montage_Play(FlaskMontage, 1.f, EMontagePlayReturnType::MontageLength, StartPosition);
	const FAnimMontageInstance* MontageInstance = Length > 0.f ? AnimInstance->GetActiveInstanceForMontage(FlaskMontage) : nullptr;
	if (!MontageInstance)
	{
		return false;
	}
	MontageInstanceID = MontageInstance->GetInstanceID();
	BindMontageEvents(*AnimInstance);
	ASC->OpenMontageWindowsAt(*FlaskMontage, StartPosition, MontageInstanceID);
	++DrinkCount;
	return true;
}

void UBFFlaskAbility::BindMontageEvents(UAnimInstance& AnimInstance)
{
	FOnMontageBlendingOutStarted BlendingOut = FOnMontageBlendingOutStarted::CreateUObject(this, &ThisClass::OnMontageBlendingOut, MontageGeneration);
	AnimInstance.Montage_SetBlendingOutDelegate(BlendingOut, FlaskMontage);
	if (BoundAnimInstance.Get() != &AnimInstance)
	{
		UnbindMontageEvents();
		AnimInstance.OnPlayMontageNotifyBegin.AddDynamic(this, &ThisClass::OnMontageNotifyBegin);
		BoundAnimInstance = &AnimInstance;
	}
}

void UBFFlaskAbility::UnbindMontageEvents()
{
	if (UAnimInstance* AnimInstance = BoundAnimInstance.Get())
	{
		AnimInstance->OnPlayMontageNotifyBegin.RemoveDynamic(this, &ThisClass::OnMontageNotifyBegin);
	}
	BoundAnimInstance.Reset();
}

void UBFFlaskAbility::OnMontageNotifyBegin(FName NotifyName, const FBranchingPointNotifyPayload& Payload)
{
	if (NotifyName == HealNotifyName && Payload.SequenceAsset == FlaskMontage && Payload.MontageInstanceID == MontageInstanceID)
	{
		Heal(TEXT("notify"));
	}
}

void UBFFlaskAbility::OnMontageBlendingOut(UAnimMontage* Montage, bool bInterrupted, int32 Generation)
{
	if (Generation != MontageGeneration || !IsActive())
	{
		return;
	}
	UE_LOG(LogBossFight, Log, TEXT("BFFlask montage blending out ability=%s interrupted=%d frame=%llu time=%.4f"), *GetName(), bInterrupted ? 1 : 0, GFrameCounter, GetWorld()->GetTimeSeconds());
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, bInterrupted);
}

void UBFFlaskAbility::Heal(const TCHAR* Trigger)
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	const float ChargesBefore = GetFlaskCharges();
	if (!ASC || !BFFlaskRules::ShouldHeal(bHealedThisDrink, ChargesBefore))
	{
		return;
	}
	bHealedThisDrink = true;
	if (ChargeCostEffect)
	{
		ASC->ApplyGameplayEffectToSelf(ChargeCostEffect->GetDefaultObject<UGameplayEffect>(), 1.f, ASC->MakeEffectContext());
	}
	const float HPBefore = ASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
	if (HealEffect)
	{
		ASC->ApplyGameplayEffectToSelf(HealEffect->GetDefaultObject<UGameplayEffect>(), 1.f, ASC->MakeEffectContext());
	}
	UE_LOG(LogBossFight, Log, TEXT("BFFlask heal trigger=%s drink=%d hp=%.2f->%.2f charges=%.0f->%.0f frame=%llu time=%.4f"), Trigger, DrinkCount, HPBefore,
		ASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()), ChargesBefore, GetFlaskCharges(), GFrameCounter, GetWorld()->GetTimeSeconds());
}

void UBFFlaskAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsActive())
	{
		UE_LOG(LogBossFight, Log, TEXT("BFFlask ended ability=%s drinks=%d healed=%d frame=%llu time=%.4f cancelled=%d"), *GetName(), DrinkCount, bHealedThisDrink ? 1 : 0, GFrameCounter,
			GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0, bWasCancelled ? 1 : 0);
		++MontageGeneration;
		bChainQueued = false;
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->RegisterGameplayTagEvent(InputCancelWindowTag, EGameplayTagEventType::NewOrRemoved).Remove(ChainWindowHandle);
		}
		ChainWindowHandle.Reset();
		UAnimInstance* AnimInstance = ActorInfo ? ActorInfo->GetAnimInstance() : nullptr;
		if (bWasCancelled && AnimInstance && FlaskMontage && AnimInstance->Montage_IsActive(FlaskMontage))
		{
			AnimInstance->Montage_StopWithBlendOut(CancelBlendOut, FlaskMontage);
		}
		UnbindMontageEvents();
		CloseOwnMontageWindows();
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

TOptional<float> UBFFlaskAbility::FindHealMontagePosition() const
{
	if (!FlaskMontage || HealNotifyName.IsNone())
	{
		return {};
	}
	for (const FAnimNotifyEvent& Event : FlaskMontage->Notifies)
	{
		const UAnimNotify_PlayMontageNotify* Notify = Cast<UAnimNotify_PlayMontageNotify>(Event.Notify);
		if (Notify && FName(Notify->GetNotifyName()) == HealNotifyName)
		{
			return Event.GetTriggerTime();
		}
	}
	return {};
}

float UBFFlaskAbility::GetFlaskCharges() const
{
	const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	return ASC ? ASC->GetNumericAttribute(UBFPlayerAttributeSet::GetFlaskChargesAttribute()) : 0.f;
}

void UBFFlaskAbility::CloseOwnMontageWindows()
{
	UBFAbilitySystemComponent* ASC = Cast<UBFAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (ASC && MontageInstanceID != INDEX_NONE)
	{
		ASC->CloseMontageWindows(MontageInstanceID, MontageWindowTags);
	}
	MontageInstanceID = INDEX_NONE;
}
