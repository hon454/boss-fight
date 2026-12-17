#pragma once

#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "BFAnimNotifyState_BossProjectile.generated.h"

class UBFBossProjectileDefinition;

// While open, the boss sends Projectile's hit spheres from its body (UBFBossProjectileComponent), one per EmitInterval: a
// stream such as a breath. A single shot uses UBFAnimNotify_BossProjectile.
UCLASS(meta = (DisplayName = "BF Boss Projectile"))
class BOSSFIGHT_API UBFAnimNotifyState_BossProjectile : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Projectile")
	TObjectPtr<const UBFBossProjectileDefinition> Projectile;
};
