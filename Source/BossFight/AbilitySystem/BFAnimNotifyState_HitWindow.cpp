#include "AbilitySystem/BFAnimNotifyState_HitWindow.h"

#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifyQueue.h"
#include "Combat/BFHitSweepComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

UBFAnimNotifyState_HitWindow::UBFAnimNotifyState_HitWindow()
{
	GrantedTag = BFGameplayTags::State_HitWindow;
}

void UBFAnimNotifyState_HitWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	UBFHitSweepComponent* HitSweep = FindHitSweep(MeshComp);
	const FAnimNotifyEvent* Event = EventReference.GetNotify();
	if (HitSweep && Event)
	{
		HitSweep->BeginHitWindow(Cast<UAnimMontage>(Animation), Event->GetTriggerTime(), Event->GetEndTriggerTime());
	}
}

void UBFAnimNotifyState_HitWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	UBFHitSweepComponent* HitSweep = FindHitSweep(MeshComp);
	const FAnimNotifyEvent* Event = EventReference.GetNotify();
	if (HitSweep && Event)
	{
		HitSweep->EndHitWindow(Cast<UAnimMontage>(Animation), Event->GetTriggerTime());
	}

	Super::NotifyEnd(MeshComp, Animation, EventReference);
}

UBFHitSweepComponent* UBFAnimNotifyState_HitWindow::FindHitSweep(const USkeletalMeshComponent* MeshComp)
{
	const AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
	return Owner ? Owner->FindComponentByClass<UBFHitSweepComponent>() : nullptr;
}
