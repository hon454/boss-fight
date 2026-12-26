#pragma once

#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Boss/BFBossLookAtSettings.h"
#include "BFAnimNotifyState_BossLookAt.generated.h"

// While open, the boss's neck and head aim at its target with Settings (UBFBossAnimInstance's look-at), so an attack such as a
// fireball leaves where the head points. Outside these windows the attack clips keep their own head motion.
UCLASS(meta = (DisplayName = "BF Boss Look At"))
class BOSSFIGHT_API UBFAnimNotifyState_BossLookAt : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look At")
	TObjectPtr<const UBFBossLookAtSettings> Settings;

	// How much of the clip's head motion the aim replaces: 1 aims fully, lower values keep part of the clip's gesture.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look At", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Alpha = 1.f;

	// Windows that meet make one look-at: a breath follows the target, stops following just before it fires, and keeps its direction
	// while it burns. Their aims may differ. Their Settings may differ too, but not in PivotBone or AimDistance: the head would jump
	// where the windows meet. ChainShares blend over like the weight.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look At")
	EBFBossLookAtAim Aim = EBFBossLookAtAim::FollowTarget;
};
