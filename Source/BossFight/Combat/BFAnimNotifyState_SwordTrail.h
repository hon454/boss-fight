#pragma once

#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "BFAnimNotifyState_SwordTrail.generated.h"

// Draws the weapon's trail (UBFSwordTrailComponent) while the notify is open.
UCLASS(meta = (DisplayName = "Sword Trail"))
class BOSSFIGHT_API UBFAnimNotifyState_SwordTrail : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};
