#include "AbilitySystem/BFAnimNotifyState_GrantTag.h"

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Animation/ActiveMontageInstanceScope.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifyQueue.h"
#include "BossFight.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"

void UBFAnimNotifyState_GrantTag::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	UAbilitySystemComponent* AbilitySystem = FindAbilitySystem(MeshComp);
	if (!AbilitySystem || !GrantedTag.IsValid())
	{
		return;
	}
	const UE::Anim::FAnimNotifyMontageInstanceContext* MontageContext = EventReference.GetContextData<UE::Anim::FAnimNotifyMontageInstanceContext>();
	if (MontageContext && IsMontageInstanceStopped(MeshComp, MontageContext->MontageInstanceID))
	{
		UE_LOG(LogBossFight, Log, TEXT("BFGrantTag skipped tag=%s, montage instance %d is blending out frame=%llu"), *GrantedTag.ToString(), MontageContext->MontageInstanceID, GFrameCounter);
		return;
	}
	UBFAbilitySystemComponent* BFAbilitySystem = Cast<UBFAbilitySystemComponent>(AbilitySystem);
	if (BFAbilitySystem && MontageContext)
	{
		BFAbilitySystem->OpenMontageWindow(MontageContext->MontageInstanceID, GrantedTag);
	}
	else
	{
		AbilitySystem->AddLooseGameplayTag(GrantedTag);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFGrantTag begin tag=%s frame=%llu time=%.4f duration=%.3f"), *GrantedTag.ToString(), GFrameCounter, MeshComp->GetWorld()->GetTimeSeconds(), TotalDuration);
}

void UBFAnimNotifyState_GrantTag::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	UAbilitySystemComponent* AbilitySystem = FindAbilitySystem(MeshComp);
	if (AbilitySystem && GrantedTag.IsValid())
	{
		const UE::Anim::FAnimNotifyMontageInstanceContext* MontageContext = EventReference.GetContextData<UE::Anim::FAnimNotifyMontageInstanceContext>();
		UBFAbilitySystemComponent* BFAbilitySystem = Cast<UBFAbilitySystemComponent>(AbilitySystem);
		if (BFAbilitySystem && MontageContext)
		{
			BFAbilitySystem->CloseMontageWindow(MontageContext->MontageInstanceID, GrantedTag);
		}
		else
		{
			AbilitySystem->RemoveLooseGameplayTag(GrantedTag);
		}
		UE_LOG(LogBossFight, Log, TEXT("BFGrantTag end tag=%s frame=%llu time=%.4f"), *GrantedTag.ToString(), GFrameCounter, MeshComp->GetWorld()->GetTimeSeconds());
	}

	Super::NotifyEnd(MeshComp, Animation, EventReference);
}

FString UBFAnimNotifyState_GrantTag::GetNotifyName_Implementation() const
{
	return GrantedTag.IsValid() ? GrantedTag.ToString() : Super::GetNotifyName_Implementation();
}

FGameplayTagContainer UBFAnimNotifyState_GrantTag::GetTagsOpenAt(const UAnimSequenceBase& Animation, float Position)
{
	FGameplayTagContainer Tags;
	for (const FAnimNotifyEvent& Event : Animation.Notifies)
	{
		const UBFAnimNotifyState_GrantTag* GrantTag = Cast<UBFAnimNotifyState_GrantTag>(Event.NotifyStateClass);
		if (GrantTag && GrantTag->GrantedTag.IsValid() && Event.GetTime() <= Position && Position < Event.GetEndTriggerTime())
		{
			Tags.AddTag(GrantTag->GrantedTag);
		}
	}
	return Tags;
}

bool UBFAnimNotifyState_GrantTag::IsMontageInstanceStopped(USkeletalMeshComponent* MeshComp, int32 MontageInstanceID)
{
	UAnimInstance* AnimInstance = MeshComp ? MeshComp->GetAnimInstance() : nullptr;
	const FAnimMontageInstance* MontageInstance = AnimInstance ? AnimInstance->GetMontageInstanceForID(MontageInstanceID) : nullptr;
	return MontageInstance && MontageInstance->IsStopped();
}

UAbilitySystemComponent* UBFAnimNotifyState_GrantTag::FindAbilitySystem(const USkeletalMeshComponent* MeshComp)
{
	return MeshComp ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(MeshComp->GetOwner()) : nullptr;
}
