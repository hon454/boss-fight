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
		const FVector Root = MeshComp->GetComponentLocation();
		FVector Sum = FVector::ZeroVector;
		for (const FName Bone : Bones)
		{
			Sum += MeshComp->GetSocketLocation(Bone);
		}
		const FVector Source = Bones.IsEmpty() ? Root : Sum / Bones.Num();
		const double SourceZ = HeightBone.IsNone() ? Source.Z : MeshComp->GetSocketLocation(HeightBone).Z;
		Wind->Blow(Kind, FVector(Source.X, Source.Y, SourceZ), Root.Z);
	}
}

FString UBFAnimNotify_BossWind::GetNotifyName_Implementation() const
{
	return UEnum::GetDisplayValueAsText(Kind).ToString();
}
