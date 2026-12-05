#include "AbilitySystem/BFAnimNotifyState_GrantTag.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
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
	AbilitySystem->AddLooseGameplayTag(GrantedTag);
	UE_LOG(LogBossFight, Log, TEXT("BFGrantTag begin tag=%s frame=%llu time=%.4f duration=%.3f"), *GrantedTag.ToString(), GFrameCounter, MeshComp->GetWorld()->GetTimeSeconds(), TotalDuration);
}

void UBFAnimNotifyState_GrantTag::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	UAbilitySystemComponent* AbilitySystem = FindAbilitySystem(MeshComp);
	if (AbilitySystem && GrantedTag.IsValid())
	{
		AbilitySystem->RemoveLooseGameplayTag(GrantedTag);
		UE_LOG(LogBossFight, Log, TEXT("BFGrantTag end tag=%s frame=%llu time=%.4f"), *GrantedTag.ToString(), GFrameCounter, MeshComp->GetWorld()->GetTimeSeconds());
	}

	Super::NotifyEnd(MeshComp, Animation, EventReference);
}

FString UBFAnimNotifyState_GrantTag::GetNotifyName_Implementation() const
{
	return GrantedTag.IsValid() ? GrantedTag.ToString() : Super::GetNotifyName_Implementation();
}

UAbilitySystemComponent* UBFAnimNotifyState_GrantTag::FindAbilitySystem(const USkeletalMeshComponent* MeshComp)
{
	return MeshComp ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(MeshComp->GetOwner()) : nullptr;
}
