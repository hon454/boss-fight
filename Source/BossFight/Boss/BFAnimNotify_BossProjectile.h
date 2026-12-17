#pragma once

#include "Animation/AnimNotifies/AnimNotify.h"
#include "BFAnimNotify_BossProjectile.generated.h"

class UBFBossProjectileDefinition;

// Sends one of Projectile's spheres from the boss's body at this frame (UBFBossProjectileComponent). For a single shot such as a
// fireball; a stream of spheres such as a breath uses UBFAnimNotifyState_BossProjectile. Leave the montage tick type on Queued:
// queued notifies run after the pose is final, so the spawn socket is where this frame draws it, aim layers included.
UCLASS(meta = (DisplayName = "BF Boss Projectile Shot"))
class BOSSFIGHT_API UBFAnimNotify_BossProjectile : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Projectile")
	TObjectPtr<const UBFBossProjectileDefinition> Projectile;
};
