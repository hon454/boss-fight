#include "Boss/BFAnimNotifyState_BossProjectile.h"

#include "Boss/BFBossProjectileComponent.h"
#include "Boss/BFBossProjectileDefinition.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

namespace
{
	UBFBossProjectileComponent* FindProjectiles(const USkeletalMeshComponent* MeshComp)
	{
		const AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
		return Owner ? Owner->FindComponentByClass<UBFBossProjectileComponent>() : nullptr;
	}
}

void UBFAnimNotifyState_BossProjectile::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	if (UBFBossProjectileComponent* Projectiles = FindProjectiles(MeshComp))
	{
		Projectiles->BeginEmitting(Projectile, MeshComp);
	}
}

void UBFAnimNotifyState_BossProjectile::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	if (UBFBossProjectileComponent* Projectiles = FindProjectiles(MeshComp))
	{
		Projectiles->EndEmitting(Projectile);
	}
	Super::NotifyEnd(MeshComp, Animation, EventReference);
}

FString UBFAnimNotifyState_BossProjectile::GetNotifyName_Implementation() const
{
	return Projectile ? FString::Printf(TEXT("Projectile %s"), *Projectile->GetName()) : TEXT("Projectile");
}
