#pragma once

#include "Animation/AnimNotifies/AnimNotify.h"
#include "Footstep/BFFootstepTypes.h"
#include "GameplayTagContainer.h"
#include "BFAnimNotify_Footstep.generated.h"

UCLASS(meta = (DisplayName = "BF Footstep"))
class BOSSFIGHT_API UBFAnimNotify_Footstep : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Footstep")
	EBFFoot Foot = EBFFoot::Left;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Footstep")
	FName TraceBone;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Footstep")
	EBFFootstepStrength Strength = EBFFootstepStrength::Medium;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Footstep", meta = (Categories = "GameplayCue"))
	FGameplayTag CueTag;
};
