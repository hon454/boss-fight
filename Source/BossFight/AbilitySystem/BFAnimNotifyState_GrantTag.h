#pragma once

#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "GameplayTagContainer.h"
#include "BFAnimNotifyState_GrantTag.generated.h"

class UAbilitySystemComponent;

UCLASS(meta = (DisplayName = "Grant Gameplay Tag"))
class BOSSFIGHT_API UBFAnimNotifyState_GrantTag : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

	static FGameplayTagContainer GetTagsOpenAt(const UAnimSequenceBase& Animation, float Position);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gameplay Tag", meta = (Categories = "State"))
	FGameplayTag GrantedTag;

private:
	static UAbilitySystemComponent* FindAbilitySystem(const USkeletalMeshComponent* MeshComp);
	static bool IsMontageInstanceStopped(USkeletalMeshComponent* MeshComp, int32 MontageInstanceID);
};
