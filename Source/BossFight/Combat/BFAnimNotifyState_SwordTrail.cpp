#include "Combat/BFAnimNotifyState_SwordTrail.h"

#include "Combat/BFSwordTrailComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

namespace
{
	UBFSwordTrailComponent* FindSwordTrail(const USkeletalMeshComponent* MeshComp)
	{
		const AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
		return Owner ? Owner->FindComponentByClass<UBFSwordTrailComponent>() : nullptr;
	}
}

void UBFAnimNotifyState_SwordTrail::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	if (UBFSwordTrailComponent* SwordTrail = FindSwordTrail(MeshComp))
	{
		SwordTrail->StartTrail();
	}
}

void UBFAnimNotifyState_SwordTrail::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	if (UBFSwordTrailComponent* SwordTrail = FindSwordTrail(MeshComp))
	{
		SwordTrail->StopTrail();
	}
	Super::NotifyEnd(MeshComp, Animation, EventReference);
}
