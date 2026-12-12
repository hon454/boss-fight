#pragma once

#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Templates/SubclassOf.h"
#include "BFBossProjectileDefinition.generated.h"

class UBFAttackDefinition;
class UGameplayEffect;

UENUM(BlueprintType)
enum class EBFBossProjectilePath : uint8
{
	// Flies from the spawn point along the spawn direction and grows from StartRadius to EndRadius over Range.
	Straight,
	// Falls on an arc to the point the target stood on at launch and explodes there.
	Lob
};

// One kind of hit sphere a boss sends out of its body: the spheres of a breath, or a fireball and its explosion. The
// sphere sweeps between frames on the hit detection channel and deals HitAttack's damage.
UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossProjectileDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spawn")
	EBFBossProjectilePath Path = EBFBossProjectilePath::Straight;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spawn")
	FName SpawnBone;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spawn", meta = (Units = "cm"))
	FVector SpawnOffset = FVector::ZeroVector;

	// Flight direction in SpawnBone's space, for Straight.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spawn")
	FVector SpawnDirection = FVector::ForwardVector;

	// Keeps a Straight flight level with the ground.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spawn")
	bool bLevelDirection = true;

	// Time between spheres while the emit notify is open. 0 sends one sphere when the notify opens.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = 0.0, Units = "s"))
	float EmitInterval = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Straight", meta = (ClampMin = 0.0, Units = "cm/s"))
	float Speed = 1000.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Straight", meta = (ClampMin = 0.0, Units = "cm"))
	float StartRadius = 50.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Straight", meta = (ClampMin = 0.0, Units = "cm"))
	float EndRadius = 150.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Straight", meta = (ClampMin = 0.0, Units = "cm"))
	float Range = 2500.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lob", meta = (ClampMin = 0.01, Units = "s"))
	float FlightSeconds = 0.8f;

	// Height of the arc's top above the straight line from the spawn point to the landing point.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lob", meta = (ClampMin = 0.0, Units = "cm"))
	float ArcHeight = 300.f;

	// Radius of the fireball while it flies. 0 hits only with the explosion.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lob", meta = (ClampMin = 0.0, Units = "cm"))
	float FlightRadius = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lob", meta = (ClampMin = 0.0, Units = "cm"))
	float ExplosionRadius = 400.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lob", meta = (ClampMin = 0.0, Units = "s"))
	float ExplosionSeconds = 0.3f;

	// Shortest time between two hits of these spheres on one target within one boss attack.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = 0.0, Units = "s"))
	float MinHitInterval = 0.75f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
	TObjectPtr<const UBFAttackDefinition> HitAttack;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
	TSubclassOf<UGameplayEffect> DamageEffect;

	// Active on the boss from launch to impact, attached to the sphere's point. Empty for none.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cue", meta = (Categories = "GameplayCue"))
	FGameplayTag FlightCue;

	// Executed once at the impact point of a Lob. Empty for none.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cue", meta = (Categories = "GameplayCue"))
	FGameplayTag ExplosionCue;
};
