#pragma once

#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "BFAnimNotifyState_BossNoPush.generated.h"

class UBFBossBodyPushOutComponent;

// While open, the bodies on Bones and on the bones below them block the player but do not push him (UBFBossBodyPushOutComponent, ADR 0039).
UCLASS(meta = (DisplayName = "BF Boss No Push"))
class BOSSFIGHT_API UBFAnimNotifyState_BossNoPush : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

	// A bone takes the bones below it along: the lowest neck bone is the neck, the head and the jaw.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "No Push", meta = (GetOptions = "GetBodyBones"))
	TArray<FName> Bones;

private:
	UFUNCTION()
	TArray<FName> GetBodyBones() const;

	static UBFBossBodyPushOutComponent* FindPushOut(const USkeletalMeshComponent* MeshComp);
};
