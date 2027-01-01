#pragma once

#include "Animation/AnimNotifies/AnimNotify.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "GameplayTagContainer.h"
#include "BFAnimNotify_GameplayCue.generated.h"

// Executes CueTag once on the mesh owner, locally, and logs it. The cue may attach to the mesh.
UCLASS(meta = (DisplayName = "BF Execute Gameplay Cue"))
class BOSSFIGHT_API UBFAnimNotify_GameplayCue : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

	// What the notify does, for a cue that no animation times. Animation is only for the log.
	static void Execute(USkeletalMeshComponent& Mesh, const FGameplayTag& CueTag, FName FloorBone, const UAnimSequenceBase* Animation, bool bTurnWithOwner = false);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cue", meta = (Categories = "GameplayCue"))
	FGameplayTag CueTag;

	// The cue happens on the floor under this bone. Without a bone it happens at the mesh's origin.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cue")
	FName FloorBone;

	// The effects of the cue turn with the mesh owner: their X axis points where it faces. Without this it points along the X axis of the world.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cue")
	bool bTurnWithOwner = false;
};

// Keeps CueTag active on the mesh owner, locally, while the notify is open, and logs its start and end. The cue gets the seconds that the
// animation is past the start of the notify as its RawMagnitude.
UCLASS(meta = (DisplayName = "BF Active Gameplay Cue"))
class BOSSFIGHT_API UBFAnimNotifyState_GameplayCue : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cue", meta = (Categories = "GameplayCue"))
	FGameplayTag CueTag;
};
