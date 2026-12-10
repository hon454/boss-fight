#include "AbilitySystem/BFAbilityTask_PlayMontageWithWindows.h"

#include "AbilitySystemGlobals.h"
#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "Animation/AnimInstance.h"

UBFAbilityTask_PlayMontageWithWindows* UBFAbilityTask_PlayMontageWithWindows::PlayMontageWithWindows(UGameplayAbility* OwningAbility, FName TaskInstanceName, UAnimMontage* MontageToPlay,
	float Rate, FName StartSection, bool bStopWhenAbilityEnds, float AnimRootMotionTranslationScale, float StartTimeSeconds, bool bAllowInterruptAfterBlendOut)
{
	UAbilitySystemGlobals::NonShipping_ApplyGlobalAbilityScaler_Rate(Rate);

	UBFAbilityTask_PlayMontageWithWindows* Task = NewAbilityTask<UBFAbilityTask_PlayMontageWithWindows>(OwningAbility, TaskInstanceName);
	Task->MontageToPlay = MontageToPlay;
	Task->Rate = Rate;
	Task->StartSection = StartSection;
	Task->AnimRootMotionTranslationScale = AnimRootMotionTranslationScale;
	Task->bStopWhenAbilityEnds = bStopWhenAbilityEnds;
	Task->bAllowInterruptAfterBlendOut = bAllowInterruptAfterBlendOut;
	Task->StartTimeSeconds = StartTimeSeconds;
	return Task;
}

UBFAbilityTask_PlayMontageWithWindows* UBFAbilityTask_PlayMontageWithWindows::PlayMontageWithBlendSettings(UGameplayAbility* OwningAbility, FName TaskInstanceName,
	UAnimMontage* MontageToPlay, const FAlphaBlendArgs& BlendOut, const TOptional<FMontageBlendSettings>& BlendIn, float StartTimeSeconds)
{
	UBFAbilityTask_PlayMontageWithWindows* Task = NewAbilityTask<UBFAbilityTask_PlayMontageWithWindows>(OwningAbility, TaskInstanceName);
	Task->MontageToPlay = MontageToPlay;
	Task->Rate = 1.f;
	Task->StartSection = NAME_None;
	Task->AnimRootMotionTranslationScale = 1.f;
	Task->bStopWhenAbilityEnds = true;
	Task->bAllowInterruptAfterBlendOut = false;
	Task->StartTimeSeconds = StartTimeSeconds;
	Task->bPlaysOnAnimInstance = true;
	Task->DirectBlendIn = BlendIn;
	Task->DirectBlendOut = BlendOut;
	return Task;
}

void UBFAbilityTask_PlayMontageWithWindows::Activate()
{
	if (!Ability)
	{
		return;
	}

	if (!bPlaysOnAnimInstance)
	{
		Super::Activate();
		if (!IsFinished())
		{
			FindPlayedInstance();
		}
		return;
	}

	if (!PlayOnAnimInstance())
	{
		if (ShouldBroadcastAbilityTaskDelegates())
		{
			OnCancelled.Broadcast();
		}
	}
	SetWaitingOnAvatar();
}

bool UBFAbilityTask_PlayMontageWithWindows::PlayOnAnimInstance()
{
	UAnimInstance* AnimInstance = GetAnimInstance();
	if (!AnimInstance || !MontageToPlay)
	{
		return false;
	}
	const float Length = DirectBlendIn.IsSet()
		? AnimInstance->Montage_PlayWithBlendSettings(MontageToPlay, DirectBlendIn.GetValue(), Rate, EMontagePlayReturnType::MontageLength, StartTimeSeconds)
		: AnimInstance->Montage_Play(MontageToPlay, Rate, EMontagePlayReturnType::MontageLength, StartTimeSeconds);
	if (Length <= 0.f)
	{
		return false;
	}
	FindPlayedInstance();
	if (FAnimMontageInstance* Instance = AnimInstance->GetMontageInstanceForID(MontageInstanceID))
	{
		BindInstanceEvents(*Instance);
		return true;
	}
	return false;
}

void UBFAbilityTask_PlayMontageWithWindows::FindPlayedInstance()
{
	const UAnimInstance* AnimInstance = GetAnimInstance();
	const FAnimMontageInstance* Instance = AnimInstance && MontageToPlay ? AnimInstance->GetActiveInstanceForMontage(MontageToPlay) : nullptr;
	MontageInstanceID = Instance ? Instance->GetInstanceID() : INDEX_NONE;
	UBFAbilitySystemComponent* ASC = GetBFAbilitySystemComponent();
	if (Instance && ASC)
	{
		ASC->OpenMontageWindowsAt(*MontageToPlay, Instance->GetPosition(), MontageInstanceID);
	}
}

void UBFAbilityTask_PlayMontageWithWindows::BindInstanceEvents(FAnimMontageInstance& Instance)
{
	Instance.OnMontageBlendingOutStarted.BindUObject(this, &ThisClass::OnDirectBlendingOut);
	Instance.OnMontageEnded.BindUObject(this, &ThisClass::OnDirectEnded);
}

void UBFAbilityTask_PlayMontageWithWindows::UnbindInstanceEvents() const
{
	UAnimInstance* AnimInstance = GetAnimInstance();
	if (FAnimMontageInstance* Instance = AnimInstance && MontageInstanceID != INDEX_NONE ? AnimInstance->GetMontageInstanceForID(MontageInstanceID) : nullptr)
	{
		Instance->OnMontageBlendedInEnded.Unbind();
		Instance->OnMontageBlendingOutStarted.Unbind();
		Instance->OnMontageEnded.Unbind();
	}
}

void UBFAbilityTask_PlayMontageWithWindows::StopOwnInstance() const
{
	UAnimInstance* AnimInstance = GetAnimInstance();
	FAnimMontageInstance* Instance = AnimInstance && MontageInstanceID != INDEX_NONE ? AnimInstance->GetMontageInstanceForID(MontageInstanceID) : nullptr;
	if (!Instance || !Instance->IsActive() || !Instance->Montage)
	{
		return;
	}
	FMontageBlendSettings BlendOutSettings;
	BlendOutSettings.Blend = DirectBlendOut;
	BlendOutSettings.BlendMode = Instance->Montage->BlendModeOut;
	BlendOutSettings.BlendProfile = Instance->Montage->BlendProfileOut;
	Instance->Stop(BlendOutSettings);
}

void UBFAbilityTask_PlayMontageWithWindows::OnDirectBlendingOut(UAnimMontage* Montage, bool bInterrupted)
{
	if (!ShouldBroadcastAbilityTaskDelegates())
	{
		return;
	}
	if (bInterrupted)
	{
		OnInterrupted.Broadcast();
		EndTask();
	}
	else
	{
		OnBlendOut.Broadcast();
	}
}

void UBFAbilityTask_PlayMontageWithWindows::OnDirectEnded(UAnimMontage* Montage, bool bInterrupted)
{
	if (!bInterrupted && ShouldBroadcastAbilityTaskDelegates())
	{
		OnCompleted.Broadcast();
	}
	EndTask();
}

void UBFAbilityTask_PlayMontageWithWindows::OnDestroy(bool bInOwnerFinished)
{
	UnbindInstanceEvents();
	if (bPlaysOnAnimInstance)
	{
		if (bInOwnerFinished && bStopWhenAbilityEnds)
		{
			StopOwnInstance();
		}
		bStopWhenAbilityEnds = false;
	}
	if (UBFAbilitySystemComponent* ASC = GetBFAbilitySystemComponent(); ASC && MontageInstanceID != INDEX_NONE)
	{
		ASC->CloseMontageInstanceWindows(MontageInstanceID);
	}
	MontageInstanceID = INDEX_NONE;
	Super::OnDestroy(bInOwnerFinished);
}

UAnimInstance* UBFAbilityTask_PlayMontageWithWindows::GetAnimInstance() const
{
	const FGameplayAbilityActorInfo* ActorInfo = Ability ? Ability->GetCurrentActorInfo() : nullptr;
	return ActorInfo ? ActorInfo->GetAnimInstance() : nullptr;
}

UBFAbilitySystemComponent* UBFAbilityTask_PlayMontageWithWindows::GetBFAbilitySystemComponent() const
{
	return Cast<UBFAbilitySystemComponent>(AbilitySystemComponent.Get());
}
