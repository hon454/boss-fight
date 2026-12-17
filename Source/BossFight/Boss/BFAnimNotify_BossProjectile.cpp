#include "Boss/BFAnimNotify_BossProjectile.h"

#include "Boss/BFBossProjectileComponent.h"
#include "Boss/BFBossProjectileDefinition.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

void UBFAnimNotify_BossProjectile::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	const AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
	if (UBFBossProjectileComponent* Projectiles = Owner ? Owner->FindComponentByClass<UBFBossProjectileComponent>() : nullptr)
	{
		Projectiles->LaunchOnce(Projectile, MeshComp);
	}
}

FString UBFAnimNotify_BossProjectile::GetNotifyName_Implementation() const
{
	return Projectile ? FString::Printf(TEXT("Shot %s"), *Projectile->GetName()) : TEXT("Shot");
}
