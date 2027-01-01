#include "AbilitySystem/BFAnimNotify_GameplayCue.h"

#include "BossFight.h"
#include "Animation/AnimNotifyLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameplayCueManager.h"

namespace
{
	FGameplayCueParameters MakeParameters(USkeletalMeshComponent* MeshComp)
	{
		FGameplayCueParameters Parameters;
		AActor* Owner = MeshComp->GetOwner();
		Parameters.Instigator = Owner;
		Parameters.EffectCauser = Owner;
		Parameters.TargetAttachComponent = MeshComp;
		Parameters.Location = MeshComp->GetComponentLocation();
		return Parameters;
	}

	bool CanRun(const USkeletalMeshComponent* MeshComp, const FGameplayTag& CueTag)
	{
		const UWorld* World = MeshComp ? MeshComp->GetWorld() : nullptr;
		return CueTag.IsValid() && MeshComp->GetOwner() && World && World->IsGameWorld();
	}
}

void UBFAnimNotify_GameplayCue::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	if (MeshComp)
	{
		Execute(*MeshComp, CueTag, FloorBone, Animation, bTurnWithOwner);
	}
}

void UBFAnimNotify_GameplayCue::Execute(USkeletalMeshComponent& Mesh, const FGameplayTag& CueTag, FName FloorBone, const UAnimSequenceBase* Animation, bool bTurnWithOwner)
{
	if (!CanRun(&Mesh, CueTag))
	{
		return;
	}
	FGameplayCueParameters Parameters = MakeParameters(&Mesh);
	if (!FloorBone.IsNone())
	{
		// The mesh's origin is on the floor.
		const FVector Bone = Mesh.GetSocketLocation(FloorBone);
		Parameters.Location = FVector(Bone.X, Bone.Y, Parameters.Location.Z);
	}
	if (bTurnWithOwner)
	{
		// The effects of a cue take their rotation from its normal.
		Parameters.Normal = Mesh.GetOwner()->GetActorForwardVector();
	}
	UE_LOG(LogBossFight, Log, TEXT("BFCue execute tag=%s owner=%s animation=%s location=%s frame=%llu time=%.4f"), *CueTag.ToString(), *GetNameSafe(Mesh.GetOwner()), *GetNameSafe(Animation),
		*Parameters.Location.ToCompactString(), GFrameCounter, Mesh.GetWorld()->GetTimeSeconds());
	UGameplayCueManager::ExecuteGameplayCue_NonReplicated(Mesh.GetOwner(), CueTag, Parameters);
}

FString UBFAnimNotify_GameplayCue::GetNotifyName_Implementation() const
{
	return CueTag.IsValid() ? CueTag.ToString() : TEXT("Gameplay Cue");
}

void UBFAnimNotifyState_GameplayCue::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	if (!MeshComp || !CanRun(MeshComp, CueTag))
	{
		return;
	}
	UE_LOG(LogBossFight, Log, TEXT("BFCue add tag=%s owner=%s animation=%s duration=%.3f frame=%llu time=%.4f"), *CueTag.ToString(), *GetNameSafe(MeshComp->GetOwner()), *GetNameSafe(Animation),
		TotalDuration, GFrameCounter, MeshComp->GetWorld()->GetTimeSeconds());
	FGameplayCueParameters Parameters = MakeParameters(MeshComp);
	Parameters.RawMagnitude = UAnimNotifyLibrary::GetCurrentAnimationNotifyStateTime(EventReference);
	UGameplayCueManager::AddGameplayCue_NonReplicated(MeshComp->GetOwner(), CueTag, Parameters);
}

void UBFAnimNotifyState_GameplayCue::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	if (MeshComp && CanRun(MeshComp, CueTag))
	{
		UE_LOG(LogBossFight, Log, TEXT("BFCue remove tag=%s owner=%s animation=%s frame=%llu time=%.4f"), *CueTag.ToString(), *GetNameSafe(MeshComp->GetOwner()), *GetNameSafe(Animation), GFrameCounter,
			MeshComp->GetWorld()->GetTimeSeconds());
		UGameplayCueManager::RemoveGameplayCue_NonReplicated(MeshComp->GetOwner(), CueTag, MakeParameters(MeshComp));
	}
	Super::NotifyEnd(MeshComp, Animation, EventReference);
}

FString UBFAnimNotifyState_GameplayCue::GetNotifyName_Implementation() const
{
	return CueTag.IsValid() ? CueTag.ToString() : TEXT("Gameplay Cue");
}
