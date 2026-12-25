#include "AbilitySystem/BFFlaskAbility.h"

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFAbilityTask_PlayMontageWithWindows.h"
#include "AbilitySystem/BFAnimNotifyState_GrantTag.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFFlaskRules.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "Animation/AnimInstance.h"
#include "AnimNotifies/AnimNotify_PlayMontageNotify.h"
#include "BossFight.h"
#include "Character/BFFlaskDefinition.h"
#include "Character/BFPlayerCharacter.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameplayEffect.h"
#include "Input/BFInputBufferRules.h"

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
	InputWindowTag = BFGameplayTags::State_InputWindow_Flask;
	FlaskCancelWindowActionTags.AddTag(BFGameplayTags::State_Attack);
	FlaskCancelWindowActionTags.AddTag(BFGameplayTags::State_Dodge);
	FlaskCancelWindowActionTags.AddTag(BFGameplayTags::State_GuardHit);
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
	bChainedDrink = false;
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

	if (!IsActive())
	{
		return;
	}
	RunPress(false, 0.f);
}

void UBFFlaskAbility::ChainHeldPress()
{
	UBFAbilitySystemComponent* ASC = Cast<UBFAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (!ASC || !ASC->TakeInputHeldForCancelWindow(CurrentSpecHandle))
	{
		return;
	}
	// The notify fires inside this frame's montage advance, at the notify position. The new play is advanced by the whole frame
	// right after, so it starts earlier by the part of the frame the old play already used to reach the notify: at the end of
	// the frame it is where a chain exactly at the notify would be, and the time between two chain heals is the same at any frame length.
	float UsedThisFrame = 0.f;
	const UAnimInstance* AnimInstance = CurrentActorInfo ? CurrentActorInfo->GetAnimInstance() : nullptr;
	if (const FAnimMontageInstance* Playing = AnimInstance && FlaskMontage ? AnimInstance->GetActiveInstanceForMontage(FlaskMontage) : nullptr)
	{
		UsedThisFrame = FMath::Max(Playing->GetPosition() - Playing->GetPreviousPosition(), 0.f);
	}
	RunPress(true, UsedThisFrame);
	// The engine updates montage weights before it advances them, so the play started in this notify would keep weight 0 for
	// this frame and be left out of the pose: the UpperBody slot would play the base pose and the arm drop for a frame. Give the
	// new play the weight update it missed, with this frame's time.
	if (FAnimMontageInstance* Chained = AnimInstance && FlaskMontage ? AnimInstance->GetActiveInstanceForMontage(FlaskMontage) : nullptr)
	{
		if (Chained->GetInstanceID() == GetDrinkInstanceID() && Chained->GetWeight() <= ZERO_ANIMWEIGHT_THRESH)
		{
			Chained->UpdateWeight(GetWorld()->GetDeltaSeconds());
		}
	}
}

void UBFFlaskAbility::RunPress(bool bHeldBeforeChainOpen, float UsedThisFrame)
{
	const bool bFlaskInHand = IsFlaskInHand();
	const TOptional<float> RewindPosition = FindChainRewindMontagePosition();
	EBFFlaskPress Press = BFFlaskRules::DecideFlaskPress(bFlaskInHand, bHeldBeforeChainOpen, GetFlaskCharges());
	if (Press == EBFFlaskPress::ChainDrink && !RewindPosition.IsSet())
	{
		Press = EBFFlaskPress::Refuse;
	}
	switch (Press)
	{
	case EBFFlaskPress::ChainDrink:
	{
		const float StartPosition = FMath::Max(RewindPosition.GetValue() - UsedThisFrame, 0.f);
		UE_LOG(LogBossFight, Log, TEXT("BFFlask chain ability=%s from=%.4f used_this_frame=%.4f frame=%llu time=%.4f"), *GetName(), RewindPosition.GetValue(), UsedThisFrame, GFrameCounter,
			GetWorld()->GetTimeSeconds());
		bHealedThisDrink = false;
		bChainedDrink = true;
		if (PlayDrink(StartPosition, &ChainBlendIn))
		{
			// This frame the engine merges the new play's notify states with the old play's, so their NotifyBegin comes a frame late.
			// Open the windows now, or a press in this frame would expire.
			if (UBFAbilitySystemComponent* ASC = Cast<UBFAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
			{
				ASC->OpenMontageWindowsAt(*FlaskMontage, RewindPosition.GetValue(), GetDrinkInstanceID());
			}
		}
		break;
	}
	case EBFFlaskPress::DrawAgain:
		UE_LOG(LogBossFight, Log, TEXT("BFFlask draw again ability=%s frame=%llu time=%.4f"), *GetName(), GFrameCounter, GetWorld()->GetTimeSeconds());
		bHealedThisDrink = false;
		bChainedDrink = false;
		PlayDrink(0.f, nullptr);
		break;
	case EBFFlaskPress::Refuse:
		UE_LOG(LogBossFight, Log, TEXT("BFFlask press refused ability=%s in_hand=%d held_before_chain_open=%d charges=%.0f frame=%llu"), *GetName(), bFlaskInHand ? 1 : 0,
			bHeldBeforeChainOpen ? 1 : 0, GetFlaskCharges(), GFrameCounter);
		break;
	}
}

bool UBFFlaskAbility::IsFlaskInHand() const
{
	// Read from the montage position: at 2.15 s the Flask cancel window can open a frame before State.FlaskVisible closes.
	const UAnimInstance* AnimInstance = CurrentActorInfo ? CurrentActorInfo->GetAnimInstance() : nullptr;
	if (!FlaskMontage || !AnimInstance || !AnimInstance->Montage_IsActive(FlaskMontage))
	{
		return false;
	}
	return UBFAnimNotifyState_GrantTag::GetTagsOpenAt(*FlaskMontage, AnimInstance->Montage_GetPosition(FlaskMontage)).HasTagExact(BFGameplayTags::State_FlaskVisible);
}

bool UBFFlaskAbility::ShouldShowChainMotion() const
{
	const UAnimInstance* AnimInstance = CurrentActorInfo ? CurrentActorInfo->GetAnimInstance() : nullptr;
	const UBFAbilitySystemComponent* ASC = Cast<UBFAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	const TOptional<float> Join = FindChainMotionJoinMontagePosition();
	const TOptional<float> Leave = FindChainMotionLeaveMontagePosition();
	const TOptional<float> ChainOpen = FindChainOpenMontagePosition();
	if (!AnimInstance || !ASC || !Join || !Leave || !ChainOpen || !AnimInstance->Montage_IsActive(FlaskMontage))
	{
		return false;
	}
	FBFFlaskChainMotionInput Input;
	Input.MontagePosition = AnimInstance->Montage_GetPosition(FlaskMontage);
	Input.JoinPosition = *Join;
	Input.LeavePosition = *Leave;
	Input.ChainOpenPosition = *ChainOpen;
	Input.bChainedDrink = bChainedDrink;
	Input.bNextDrinkWaits = BFFlaskRules::IsNextDrinkWaiting(BFInputBufferRules::IsHeldForCancelWindow(ASC->GetBufferedInput(), BFGameplayTags::InputTag_Flask), bHealedThisDrink, GetFlaskCharges());
	return BFFlaskRules::ShouldShowChainMotion(Input);
}

const UBFFlaskAbility* UBFFlaskAbility::FindActive(const UAbilitySystemComponent& ASC)
{
	for (const FGameplayAbilitySpec& Spec : ASC.GetActivatableAbilities())
	{
		const UBFFlaskAbility* Flask = Spec.IsActive() ? Cast<UBFFlaskAbility>(Spec.GetPrimaryInstance()) : nullptr;
		if (Flask)
		{
			return Flask;
		}
	}
	return nullptr;
}

bool UBFFlaskAbility::PlayDrink(float StartPosition, const FMontageBlendSettings* BlendIn)
{
	UAnimInstance* AnimInstance = CurrentActorInfo ? CurrentActorInfo->GetAnimInstance() : nullptr;
	if (!FlaskMontage || !AnimInstance)
	{
		return false;
	}

	EndDrinkTask();
	DrinkTask = UBFAbilityTask_PlayMontageWithWindows::PlayMontageWithBlendSettings(this, NAME_None, FlaskMontage, CancelBlendOut,
		BlendIn ? TOptional<FMontageBlendSettings>(*BlendIn) : TOptional<FMontageBlendSettings>(), StartPosition);
	DrinkTask->OnBlendOut.AddDynamic(this, &ThisClass::OnDrinkBlendOut);
	DrinkTask->OnInterrupted.AddDynamic(this, &ThisClass::OnDrinkInterrupted);
	DrinkTask->ReadyForActivation();
	if (GetDrinkInstanceID() == INDEX_NONE)
	{
		return false;
	}
	BindMontageNotifies(*AnimInstance);
	++DrinkCount;
	return true;
}

void UBFFlaskAbility::EndDrinkTask()
{
	if (!DrinkTask)
	{
		return;
	}
	DrinkTask->OnBlendOut.RemoveAll(this);
	DrinkTask->OnInterrupted.RemoveAll(this);
	DrinkTask->EndTask();
	DrinkTask = nullptr;
}

int32 UBFFlaskAbility::GetDrinkInstanceID() const
{
	return DrinkTask ? DrinkTask->GetMontageInstanceID() : INDEX_NONE;
}

void UBFFlaskAbility::BindMontageNotifies(UAnimInstance& AnimInstance)
{
	if (BoundAnimInstance.Get() != &AnimInstance)
	{
		UnbindMontageNotifies();
		AnimInstance.OnPlayMontageNotifyBegin.AddDynamic(this, &ThisClass::OnMontageNotifyBegin);
		BoundAnimInstance = &AnimInstance;
	}
}

void UBFFlaskAbility::UnbindMontageNotifies()
{
	if (UAnimInstance* AnimInstance = BoundAnimInstance.Get())
	{
		AnimInstance->OnPlayMontageNotifyBegin.RemoveDynamic(this, &ThisClass::OnMontageNotifyBegin);
	}
	BoundAnimInstance.Reset();
}

void UBFFlaskAbility::OnMontageNotifyBegin(FName NotifyName, const FBranchingPointNotifyPayload& Payload)
{
	if (Payload.SequenceAsset != FlaskMontage || Payload.MontageInstanceID != GetDrinkInstanceID())
	{
		return;
	}
	if (NotifyName == HealNotifyName)
	{
		Heal(TEXT("notify"));
	}
	else if (!ChainOpenNotifyName.IsNone() && NotifyName == ChainOpenNotifyName)
	{
		ChainHeldPress();
	}
}

void UBFFlaskAbility::OnDrinkBlendOut()
{
	UE_LOG(LogBossFight, Log, TEXT("BFFlask montage blending out ability=%s interrupted=0 frame=%llu time=%.4f"), *GetName(), GFrameCounter, GetWorld()->GetTimeSeconds());
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UBFFlaskAbility::OnDrinkInterrupted()
{
	UE_LOG(LogBossFight, Log, TEXT("BFFlask montage blending out ability=%s interrupted=1 frame=%llu time=%.4f"), *GetName(), GFrameCounter, GetWorld()->GetTimeSeconds());
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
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
	ExecuteHealCue(*ASC);
}

void UBFFlaskAbility::ExecuteHealCue(UAbilitySystemComponent& ASC) const
{
	ABFPlayerCharacter* Player = Cast<ABFPlayerCharacter>(GetAvatarActorFromActorInfo());
	if (!Player)
	{
		return;
	}
	const float Height = Player->FlaskDefinition ? Player->FlaskDefinition->HealCueHeight : 0.f;
	FGameplayCueParameters Parameters;
	Parameters.Instigator = Player;
	Parameters.EffectCauser = Player;
	// The capsule, not the mesh: the effect stays upright while the body leans into the drink.
	Parameters.TargetAttachComponent = Player->GetRootComponent();
	Parameters.Location = Player->GetActorLocation() + FVector::UpVector * Height;
	ASC.ExecuteGameplayCue(BFGameplayTags::GameplayCue_Player_Flask_Heal, Parameters);
}

void UBFFlaskAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsActive())
	{
		UE_LOG(LogBossFight, Log, TEXT("BFFlask ended ability=%s drinks=%d healed=%d frame=%llu time=%.4f cancelled=%d"), *GetName(), DrinkCount, bHealedThisDrink ? 1 : 0, GFrameCounter,
			GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0, bWasCancelled ? 1 : 0);
		UnbindMontageNotifies();
	}
	DrinkTask = nullptr;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

TOptional<float> UBFFlaskAbility::FindHealMontagePosition() const
{
	return FindNotifyMontagePosition(HealNotifyName);
}

TOptional<float> UBFFlaskAbility::FindChainRewindMontagePosition() const
{
	return FindNotifyMontagePosition(ChainRewindNotifyName);
}

TOptional<float> UBFFlaskAbility::FindChainOpenMontagePosition() const
{
	return FindNotifyMontagePosition(ChainOpenNotifyName);
}

TOptional<float> UBFFlaskAbility::FindChainMotionJoinMontagePosition() const
{
	return FindNotifyMontagePosition(ChainMotionJoinNotifyName);
}

TOptional<float> UBFFlaskAbility::FindChainMotionLeaveMontagePosition() const
{
	return FindNotifyMontagePosition(ChainMotionLeaveNotifyName);
}

TOptional<float> UBFFlaskAbility::FindNotifyMontagePosition(FName NotifyName) const
{
	if (!FlaskMontage || NotifyName.IsNone())
	{
		return {};
	}
	for (const FAnimNotifyEvent& Event : FlaskMontage->Notifies)
	{
		const UAnimNotify_PlayMontageNotify* Notify = Cast<UAnimNotify_PlayMontageNotify>(Event.Notify);
		if (Notify && FName(Notify->GetNotifyName()) == NotifyName)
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
