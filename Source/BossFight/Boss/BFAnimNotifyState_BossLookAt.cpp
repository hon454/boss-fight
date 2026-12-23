#include "Boss/BFAnimNotifyState_BossLookAt.h"

#include "Boss/BFBossAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"

namespace
{
	UBFBossAnimInstance* FindBossAnimInstance(const USkeletalMeshComponent* MeshComp)
	{
		return MeshComp ? Cast<UBFBossAnimInstance>(MeshComp->GetAnimInstance()) : nullptr;
	}
}

void UBFAnimNotifyState_BossLookAt::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	if (UBFBossAnimInstance* AnimInstance = FindBossAnimInstance(MeshComp))
	{
		AnimInstance->OpenLookAtWindow(Settings, Alpha, Aim);
	}
}

void UBFAnimNotifyState_BossLookAt::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	if (UBFBossAnimInstance* AnimInstance = FindBossAnimInstance(MeshComp))
	{
		AnimInstance->CloseLookAtWindow(Settings, Aim);
	}
	Super::NotifyEnd(MeshComp, Animation, EventReference);
}

FString UBFAnimNotifyState_BossLookAt::GetNotifyName_Implementation() const
{
	const FString AimName = StaticEnum<EBFBossLookAtAim>()->GetNameStringByValue(static_cast<int64>(Aim));
	return Settings ? FString::Printf(TEXT("Look At %s %s"), *AimName, *Settings->GetName()) : TEXT("Look At");
}
