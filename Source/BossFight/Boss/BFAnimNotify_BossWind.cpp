#include "Boss/BFAnimNotify_BossWind.h"

#include "Boss/BFBossWindComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

void UBFAnimNotify_BossWind::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	const AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
	if (UBFBossWindComponent* Wind = Owner ? Owner->FindComponentByClass<UBFBossWindComponent>() : nullptr)
	{
		// The socket location of no name is the mesh's origin.
		Wind->Blow(Kind, MeshComp->GetSocketLocation(Bone));
	}
}

FString UBFAnimNotify_BossWind::GetNotifyName_Implementation() const
{
	return UEnum::GetDisplayValueAsText(Kind).ToString();
}
