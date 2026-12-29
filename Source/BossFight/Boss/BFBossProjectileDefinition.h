#pragma once

#include "Boss/BFBossMouth.h"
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

	// Straight only: when set, flies along the line Mouth.Lean picks inside the open mouth instead of along SpawnDirection. bAimAtTarget then
	// turns it toward the target inside its cone.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spawn")
	FBFBossMouth Mouth;

	// Keeps a Straight flight level with the ground.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spawn")
	bool bLevelDirection = true;

	// Straight only: flies at the boss's target instead of along SpawnDirection (or the mouth), turned back inside a cone of
	// MaxAimAngleDegrees around it. The aim point is the target's location plus TargetOffset, taken when the sphere leaves.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spawn")
	bool bAimAtTarget = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spawn", meta = (EditCondition = "bAimAtTarget", ClampMin = 0.0, ClampMax = 90.0, Units = "deg"))
	float MaxAimAngleDegrees = 20.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spawn", meta = (EditCondition = "bAimAtTarget", Units = "cm"))
	FVector TargetOffset = FVector::ZeroVector;

	// Straight only: this many spheres leave together, spread evenly over FanDegrees from edge to edge around the flight direction.
	// They count as one attack: a target one of them hit is held by MinHitInterval for all of them.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fan", meta = (ClampMin = 1))
	int32 FanCount = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fan", meta = (EditCondition = "FanCount > 1", ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float FanDegrees = 0.f;

	// The side the fan opens toward, in SpawnBone's space. The last sphere leaves on this side.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fan", meta = (EditCondition = "FanCount > 1"))
	FVector FanSide = FVector::RightVector;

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

	// Straight only: the sphere stops where it first touches the world or a target it can hit, and explodes there like a Lob
	// (ExplosionRadius, ExplosionSeconds, ExplosionCue). Off, it flies through everything to the end of Range.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Straight")
	bool bExplodeOnImpact = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lob", meta = (ClampMin = 0.01, Units = "s"))
	float FlightSeconds = 0.8f;

	// Height of the arc's top above the straight line from the spawn point to the landing point.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lob", meta = (ClampMin = 0.0, Units = "cm"))
	float ArcHeight = 300.f;

	// Radius of the fireball while it flies. 0 hits only with the explosion.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lob", meta = (ClampMin = 0.0, Units = "cm"))
	float FlightRadius = 0.f;

	// The explosion of a Lob, and of a Straight sphere with bExplodeOnImpact.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Explosion", meta = (ClampMin = 0.0, Units = "cm"))
	float ExplosionRadius = 400.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Explosion", meta = (ClampMin = 0.0, Units = "s"))
	float ExplosionSeconds = 0.3f;

	// Shortest time between two hits of these spheres on one target within one boss attack.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = 0.0, Units = "s"))
	float MinHitInterval = 0.75f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
	TObjectPtr<const UBFAttackDefinition> HitAttack;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
	TSubclassOf<UGameplayEffect> DamageEffect;

	// Executed once each time spheres leave, a fan once, at the point they leave from and facing their way. The cue can attach its effect
	// to SpawnBone. Empty for none.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cue", meta = (Categories = "GameplayCue"))
	FGameplayTag LaunchCue;

	// Active on the boss from launch to impact, attached to the sphere's point. Empty for none.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cue", meta = (Categories = "GameplayCue"))
	FGameplayTag FlightCue;

	// Straight only: the flight cue of a sphere that reaches the end of Range without exploding flies on for this long and then ends. It hits
	// nothing on the way. The cue's effects get the elapsed share, 0 to 1, as the Niagara parameter User.FlightFade and must fade by it.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cue", meta = (ClampMin = 0.0, Units = "s"))
	float FlightFadeSeconds = 0.3f;

	// Executed once where the sphere explodes. Empty for none.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cue", meta = (Categories = "GameplayCue"))
	FGameplayTag ExplosionCue;
};
