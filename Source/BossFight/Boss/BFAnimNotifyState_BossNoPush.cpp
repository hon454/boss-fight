#include "Boss/BFAnimNotifyState_BossNoPush.h"

#include "Animation/AnimSequenceBase.h"
#include "Animation/Skeleton.h"
#include "Boss/BFBossBodyPushOutComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"

void UBFAnimNotifyState_BossNoPush::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	if (UBFBossBodyPushOutComponent* PushOut = FindPushOut(MeshComp))
	{
		PushOut->OpenNoPushWindow(*this, Bones);
	}
}

void UBFAnimNotifyState_BossNoPush::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	if (UBFBossBodyPushOutComponent* PushOut = FindPushOut(MeshComp))
	{
		PushOut->CloseNoPushWindow(*this);
	}
	Super::NotifyEnd(MeshComp, Animation, EventReference);
}

FString UBFAnimNotifyState_BossNoPush::GetNotifyName_Implementation() const
{
	return FString::Printf(TEXT("No Push %s"), *FString::JoinBy(Bones, TEXT(" "), [](const FName Bone) { return Bone.ToString(); }));
}

TArray<FName> UBFAnimNotifyState_BossNoPush::GetBodyBones() const
{
	TArray<FName> Names;
#if WITH_EDITOR
	const UAnimSequenceBase* Animation = GetTypedOuter<UAnimSequenceBase>();
	const USkeleton* Skeleton = Animation ? Animation->GetSkeleton() : nullptr;
	const USkeletalMesh* Mesh = Skeleton ? Skeleton->GetPreviewMesh() : nullptr;
	if (const UPhysicsAsset* Asset = Mesh ? Mesh->GetPhysicsAsset() : nullptr)
	{
		for (const USkeletalBodySetup* Setup : Asset->SkeletalBodySetups)
		{
			if (Setup)
			{
				Names.Add(Setup->BoneName);
			}
		}
	}
#endif
	return Names;
}

UBFBossBodyPushOutComponent* UBFAnimNotifyState_BossNoPush::FindPushOut(const USkeletalMeshComponent* MeshComp)
{
	const AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
	return Owner ? Owner->FindComponentByClass<UBFBossBodyPushOutComponent>() : nullptr;
}
