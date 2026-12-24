#include "AbilitySystem/BFAbilitySystemComponent.h"

#include "AbilitySystem/BFAnimNotifyState_GrantTag.h"
#include "AbilitySystem/BFGameplayAbility.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFStaminaRules.h"
#include "Animation/AnimSequenceBase.h"
#include "AbilitySystemGlobals.h"
#include "BossFight.h"
#include "Engine/World.h"
#include "GameplayCueManager.h"
#include "HAL/IConsoleManager.h"

namespace
{
#if !UE_BUILD_SHIPPING
	TAutoConsoleVariable<int32> CVarWaiveStaminaCost(
		TEXT("bf.Cheat.WaiveStaminaCost"),
		-1,
		TEXT("Stamina cost cheat. -1 follows bWaiveStaminaCost of DA_Combat, 0 spends Stamina, 1 spends none."));
#endif
}

void FBFInputBufferTickFunction::ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread, const FGraphEventRef& MyCompletionGraphEvent)
{
	FActorComponentTickFunction::ExecuteTickHelper(Target, false, DeltaTime, TickType, [this](float DilatedTime)
	{
		Target->FlushInputBuffer();
	});
}

FString FBFInputBufferTickFunction::DiagnosticMessage()
{
	return GetFullNameSafe(Target) + TEXT("[UBFAbilitySystemComponent::FlushInputBuffer]");
}

FName FBFInputBufferTickFunction::DiagnosticContext(bool bDetailed)
{
	if (bDetailed)
	{
		return FName(*FString::Printf(TEXT("BFInputBufferTick/%s"), *GetFullNameSafe(Target)));
	}
	return FName("BFInputBufferTick");
}

UBFAbilitySystemComponent::UBFAbilitySystemComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputBufferTick.bCanEverTick = true;
	InputBufferTick.bStartWithTickEnabled = true;
	InputBufferTick.TickGroup = TG_PrePhysics;
}

void UBFAbilitySystemComponent::RegisterComponentTickFunctions(bool bRegister)
{
	Super::RegisterComponentTickFunctions(bRegister);

	if (bRegister)
	{
		if (SetupActorComponentTickFunction(&InputBufferTick))
		{
			InputBufferTick.Target = this;
		}
	}
	else if (InputBufferTick.IsTickFunctionRegistered())
	{
		InputBufferTick.UnRegisterTickFunction();
	}
}

void UBFAbilitySystemComponent::FlushInputBufferBefore(FTickFunction& TickFunction)
{
	TickFunction.AddPrerequisite(this, InputBufferTick);
}

FGameplayAbilitySpecHandle UBFAbilitySystemComponent::GrantAbility(const FBFAbilityGrant& Grant, const UObject* SourceObject)
{
	if (!Grant.Ability)
	{
		return FGameplayAbilitySpecHandle();
	}

	FGameplayAbilitySpec Spec(Grant.Ability, 1, INDEX_NONE, const_cast<UObject*>(SourceObject));
	if (Grant.InputTag.IsValid())
	{
		Spec.GetDynamicSpecSourceTags().AddTag(Grant.InputTag);
	}
	return GiveAbility(Spec);
}

void UBFAbilitySystemComponent::AbilityInputTagPressed(const FGameplayTag& InputTag)
{
	const TArray<FGameplayAbilitySpecHandle> Handles = FindSpecsBoundToInputTag(InputTag);
	UE_LOG(LogBossFight, Log, TEXT("%s: input tag pressed %s, bound abilities %d"), *GetNameSafe(GetOwner()), *InputTag.ToString(), Handles.Num());

	if (IsDead())
	{
		UE_LOG(LogBossFight, Log, TEXT("%s: input dropped %s, owner is dead frame=%llu"), *GetNameSafe(GetOwner()), *InputTag.ToString(), GFrameCounter);
		return;
	}

	if (!GetInputCancelPolicy(Handles).IsBuffered())
	{
		PressBoundAbilities(Handles);
		return;
	}

	switch (DecideInput(Handles))
	{
	case EBFBufferedInputDecision::Execute:
		InputBuffer.Clear();
		PressBoundAbilities(Handles);
		break;
	case EBFBufferedInputDecision::Hold:
	{
		FGameplayTagContainer OwnedTags;
		GetOwnedGameplayTags(OwnedTags);
		const FGameplayTagContainer NoExpiryWhileTags = BFInputBufferRules::GetNoExpiryWhileTags(OwnedTags, GetInputCancelPolicy(Handles));
		InputBuffer.Store(InputTag, GetInputBufferNow(), NoExpiryWhileTags);
		UE_LOG(LogBossFight, Log, TEXT("%s: input buffer held %s frame=%llu waits_for_cancel_window=%d"), *GetNameSafe(GetOwner()), *InputTag.ToString(), GFrameCounter, NoExpiryWhileTags.IsEmpty() ? 0 : 1);
		break;
	}
	case EBFBufferedInputDecision::Drop:
		InputBuffer.Clear();
		UE_LOG(LogBossFight, Log, TEXT("%s: input buffer dropped %s, cost cannot be paid frame=%llu"), *GetNameSafe(GetOwner()), *InputTag.ToString(), GFrameCounter);
		break;
	case EBFBufferedInputDecision::Expire:
		break;
	}
}

void UBFAbilitySystemComponent::AbilityInputTagReleased(const FGameplayTag& InputTag)
{
	const TArray<FGameplayAbilitySpecHandle> Handles = FindSpecsBoundToInputTag(InputTag);
	UE_LOG(LogBossFight, Log, TEXT("%s: input tag released %s, bound abilities %d"), *GetNameSafe(GetOwner()), *InputTag.ToString(), Handles.Num());

	if (InputBuffer.MarkReleased(InputTag))
	{
		return;
	}
	ReleaseBoundAbilities(Handles);
}

bool UBFAbilitySystemComponent::CanActivateAbilityBoundToInputTag(const FGameplayTag& InputTag) const
{
	for (const FGameplayAbilitySpecHandle& Handle : FindSpecsBoundToInputTag(InputTag))
	{
		const FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Handle);
		if (Spec && Spec->Ability && !Spec->IsActive() && Spec->Ability->CanActivateAbility(Handle, AbilityActorInfo.Get()))
		{
			return true;
		}
	}
	return false;
}

void UBFAbilitySystemComponent::FlushInputBuffer()
{
	const TOptional<FBFBufferedInput>& Stored = InputBuffer.GetStored();
	if (!Stored.IsSet())
	{
		return;
	}
	if (IsDead())
	{
		ClearInputBuffer();
		return;
	}

	const FGameplayTag InputTag = Stored->InputTag;
	const TArray<FGameplayAbilitySpecHandle> Handles = FindSpecsBoundToInputTag(InputTag);
	const FBFInputCancelPolicy Policy = GetInputCancelPolicy(Handles);
	FGameplayTagContainer OwnedTags;
	GetOwnedGameplayTags(OwnedTags);

	const bool bWaitedForCancelWindow = Stored->WaitsForCancelWindow();
	InputBuffer.SetNoExpiryWhileTags(BFInputBufferRules::KeepNoExpiryWhileTags(OwnedTags, Policy, *Stored));
	if (bWaitedForCancelWindow && !Stored->WaitsForCancelWindow())
	{
		UE_LOG(LogBossFight, Log, TEXT("%s: input buffer stops waiting for cancel window %s frame=%llu"), *GetNameSafe(GetOwner()), *InputTag.ToString(), GFrameCounter);
	}

	switch (BFInputBufferRules::DecideStoredInput(OwnedTags, Policy, CanPayInputCost(Handles), *Stored, GetInputBufferNow(), InputBufferSeconds))
	{
	case EBFBufferedInputDecision::Execute:
	{
		const bool bReleased = Stored->bReleased;
		InputBuffer.Clear();
		UE_LOG(LogBossFight, Log, TEXT("%s: input buffer executed %s frame=%llu"), *GetNameSafe(GetOwner()), *InputTag.ToString(), GFrameCounter);
		PressBoundAbilities(Handles);
		if (bReleased)
		{
			ReleaseBoundAbilities(Handles);
		}
		break;
	}
	case EBFBufferedInputDecision::Hold:
		break;
	case EBFBufferedInputDecision::Drop:
		InputBuffer.Clear();
		UE_LOG(LogBossFight, Log, TEXT("%s: input buffer dropped %s, cost cannot be paid frame=%llu"), *GetNameSafe(GetOwner()), *InputTag.ToString(), GFrameCounter);
		break;
	case EBFBufferedInputDecision::Expire:
		InputBuffer.Clear();
		UE_LOG(LogBossFight, Log, TEXT("%s: input buffer expired %s frame=%llu"), *GetNameSafe(GetOwner()), *InputTag.ToString(), GFrameCounter);
		break;
	}
}

void UBFAbilitySystemComponent::OpenMontageWindow(int32 MontageInstanceID, const FGameplayTag& Tag)
{
	if (!Tag.IsValid() || IsMontageWindowOpen(MontageInstanceID, Tag))
	{
		return;
	}
	OpenMontageWindows.Emplace(MontageInstanceID, Tag);
	AddLooseGameplayTag(Tag);
}

void UBFAbilitySystemComponent::CloseMontageWindow(int32 MontageInstanceID, const FGameplayTag& Tag)
{
	if (OpenMontageWindows.RemoveSingle(TPair<int32, FGameplayTag>(MontageInstanceID, Tag)) > 0)
	{
		RemoveLooseGameplayTag(Tag);
	}
}

void UBFAbilitySystemComponent::CloseMontageInstanceWindows(int32 MontageInstanceID)
{
	for (int32 Index = OpenMontageWindows.Num() - 1; Index >= 0; --Index)
	{
		if (OpenMontageWindows[Index].Key == MontageInstanceID)
		{
			const FGameplayTag Tag = OpenMontageWindows[Index].Value;
			OpenMontageWindows.RemoveAt(Index);
			RemoveLooseGameplayTag(Tag);
		}
	}
}

void UBFAbilitySystemComponent::CloseAllMontageWindows()
{
	for (const TPair<int32, FGameplayTag>& Window : OpenMontageWindows)
	{
		RemoveLooseGameplayTag(Window.Value);
	}
	OpenMontageWindows.Reset();
}

bool UBFAbilitySystemComponent::TakeInputHeldForCancelWindow(FGameplayAbilitySpecHandle Handle)
{
	const TOptional<FBFBufferedInput>& Stored = InputBuffer.GetStored();
	if (!Stored.IsSet() || !Stored->WaitsForCancelWindow() || !FindSpecsBoundToInputTag(Stored->InputTag).Contains(Handle))
	{
		return false;
	}
	UE_LOG(LogBossFight, Log, TEXT("%s: input buffer taken by ability %s frame=%llu"), *GetNameSafe(GetOwner()), *Stored->InputTag.ToString(), GFrameCounter);
	InputBuffer.Clear();
	return true;
}

void UBFAbilitySystemComponent::ClearInputBuffer()
{
	const TOptional<FBFBufferedInput>& Stored = InputBuffer.GetStored();
	if (Stored.IsSet())
	{
		UE_LOG(LogBossFight, Log, TEXT("%s: input buffer cleared %s frame=%llu"), *GetNameSafe(GetOwner()), *Stored->InputTag.ToString(), GFrameCounter);
	}
	InputBuffer.Clear();
}

bool UBFAbilitySystemComponent::IsDead() const
{
	return HasMatchingGameplayTag(BFGameplayTags::State_Dead);
}

void UBFAbilitySystemComponent::OpenMontageWindowsAt(const UAnimSequenceBase& Montage, float Position, int32 MontageInstanceID)
{
	for (const FGameplayTag& Tag : UBFAnimNotifyState_GrantTag::GetTagsOpenAt(Montage, Position))
	{
		OpenMontageWindow(MontageInstanceID, Tag);
		UE_LOG(LogBossFight, Log, TEXT("BFMontageWindow open at start tag=%s montage=%s position=%.4f instance=%d count=%d frame=%llu"), *Tag.ToString(), *Montage.GetName(), Position,
			MontageInstanceID, GetTagCount(Tag), GFrameCounter);
	}
}

bool UBFAbilitySystemComponent::IsMontageWindowOpen(int32 MontageInstanceID, const FGameplayTag& Tag) const
{
	return OpenMontageWindows.Contains(TPair<int32, FGameplayTag>(MontageInstanceID, Tag));
}

bool UBFAbilitySystemComponent::IsStaminaCostWaived() const
{
#if UE_BUILD_SHIPPING
	return bStaminaCostWaivedByDefault;
#else
	return BFStaminaRules::IsCostWaived(CVarWaiveStaminaCost.GetValueOnGameThread(), bStaminaCostWaivedByDefault);
#endif
}

double UBFAbilitySystemComponent::GetBufferedInputSecondsLeft() const
{
	const TOptional<FBFBufferedInput>& Stored = InputBuffer.GetStored();
	return Stored.IsSet() ? InputBufferSeconds - (GetInputBufferNow() - Stored->PressedSeconds) : 0.0;
}

TArray<FGameplayAbilitySpecHandle> UBFAbilitySystemComponent::FindSpecsBoundToInputTag(const FGameplayTag& InputTag) const
{
	TArray<FGameplayAbilitySpecHandle> Handles;
	if (!InputTag.IsValid())
	{
		return Handles;
	}

	for (const FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (Spec.Ability && Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
		{
			Handles.Add(Spec.Handle);
		}
	}
	return Handles;
}

FBFInputCancelPolicy UBFAbilitySystemComponent::GetInputCancelPolicy(TConstArrayView<FGameplayAbilitySpecHandle> Handles) const
{
	FBFInputCancelPolicy Policy;
	for (const FGameplayAbilitySpecHandle& Handle : Handles)
	{
		const FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Handle);
		const UBFGameplayAbility* Ability = Spec ? Cast<UBFGameplayAbility>(Spec->Ability) : nullptr;
		if (!Ability)
		{
			continue;
		}
		Policy.BlockingTags.AppendTags(Ability->InputBufferBlockingTags);
		if (Ability->InputCancelWindowTag.IsValid())
		{
			Policy.CancelWindowTags.AddTag(Ability->InputCancelWindowTag);
		}
		if (Ability->InputWindowTag.IsValid())
		{
			Policy.InputWindowTags.AddTag(Ability->InputWindowTag);
		}
	}
	return Policy;
}

bool UBFAbilitySystemComponent::CanPayInputCost(TConstArrayView<FGameplayAbilitySpecHandle> Handles) const
{
	for (const FGameplayAbilitySpecHandle& Handle : Handles)
	{
		const FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Handle);
		if (!Spec || !Spec->Ability)
		{
			continue;
		}
		const UGameplayAbility* Instance = Spec->GetPrimaryInstance();
		const UGameplayAbility* Ability = Instance ? Instance : Spec->Ability.Get();
		if (Ability->CheckCost(Handle, AbilityActorInfo.Get()))
		{
			return true;
		}
	}
	return false;
}

EBFBufferedInputDecision UBFAbilitySystemComponent::DecideInput(TConstArrayView<FGameplayAbilitySpecHandle> Handles) const
{
	FGameplayTagContainer OwnedTags;
	GetOwnedGameplayTags(OwnedTags);
	return BFInputBufferRules::DecideInput(OwnedTags, GetInputCancelPolicy(Handles), CanPayInputCost(Handles));
}

void UBFAbilitySystemComponent::PressBoundAbilities(TConstArrayView<FGameplayAbilitySpecHandle> Handles)
{
	for (const FGameplayAbilitySpecHandle& Handle : Handles)
	{
		FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Handle);
		if (!Spec)
		{
			continue;
		}

		if (Spec->IsActive())
		{
			AbilitySpecInputPressed(*Spec);
		}
		else
		{
			Spec->InputPressed = true;
			TryActivateAbility(Handle);
		}
	}
}

void UBFAbilitySystemComponent::ReleaseBoundAbilities(TConstArrayView<FGameplayAbilitySpecHandle> Handles)
{
	for (const FGameplayAbilitySpecHandle& Handle : Handles)
	{
		if (FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Handle))
		{
			AbilitySpecInputReleased(*Spec);
		}
	}
}

void UBFAbilitySystemComponent::ExecuteGameplayCueLocal(const FGameplayTag& GameplayCueTag, const FGameplayCueParameters& GameplayCueParameters) const
{
	if (UGameplayCueManager* CueManager = UAbilitySystemGlobals::Get().GetGameplayCueManager())
	{
		CueManager->HandleGameplayCue(GetAvatarActor_Direct(), GameplayCueTag, EGameplayCueEvent::Executed, GameplayCueParameters);
	}
}

double UBFAbilitySystemComponent::GetInputBufferNow() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetRealTimeSeconds() : 0.0;
}
