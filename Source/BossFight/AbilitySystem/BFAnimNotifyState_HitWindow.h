#pragma once

#include "AbilitySystem/BFAnimNotifyState_GrantTag.h"
#include "BFAnimNotifyState_HitWindow.generated.h"

class UBFHitSweepComponent;

UCLASS(meta = (DisplayName = "Hit Window"))
class BOSSFIGHT_API UBFAnimNotifyState_HitWindow : public UBFAnimNotifyState_GrantTag
{
	GENERATED_BODY()

public:
	UBFAnimNotifyState_HitWindow();

	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

private:
	static UBFHitSweepComponent* FindHitSweep(const USkeletalMeshComponent* MeshComp);
};
