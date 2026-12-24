#pragma once

#include "Combat/BFAttackDefinition.h"
#include "Engine/DataAsset.h"
#include "BFBossHitReactionSettings.generated.h"

class USkeleton;

// One part of the body that bends away from a hit.
USTRUCT(BlueprintType)
struct FBFBossHitReactionChain
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Chain")
	FName Name;

	// Root to tip. A hit on one of them bends the chain up to that bone; any other hit bends all of it.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Chain")
	TArray<FName> RotatedBones;

	// The bone the last rotated bone moves. The push distance is meant for it.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Chain")
	FName EndBone;

	// More bones whose hits belong to this chain. A struck bone climbs the skeleton until a chain claims it.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Chain")
	TArray<FName> HitBones;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Strength", meta = (ClampMin = 0.0, Units = "cm"))
	float LightDistance = 40.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Strength", meta = (ClampMin = 0.0, Units = "cm"))
	float MediumDistance = 80.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Strength", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float BodyShare = 0.f;

	// How much of the distance the whole body sinks. Negative lifts it.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Strength", meta = (ClampMin = -1.0, ClampMax = 1.0))
	float BodySag = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Strength", meta = (ClampMin = -1.0, ClampMax = 2.0))
	float UpwardBias = 0.3f;

	// How far one hit turns a bone at its peak. When the distance asks for more, the whole flinch turns the bone less in proportion.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Strength", meta = (ClampMin = 0.0, ClampMax = 90.0, Units = "deg"))
	float MaxAnglePerBone = 8.f;

	float GetDistance(EBFAttackWeight Weight) const { return Weight == EBFAttackWeight::Light ? LightDistance : MediumDistance; }
};

// A leg whose end stays where the animation has it while the body flinches.
USTRUCT(BlueprintType)
struct FBFBossHitReactionLeg
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Leg")
	FName UpperBone;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Leg")
	FName MiddleBone;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Leg")
	FName EndBone;
};

// How a boss flinches from the player's hits: a pose computed over the playing animation (ADR 0034).
UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossHitReactionSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	// The skeleton the bone names are checked against.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bones")
	TObjectPtr<USkeleton> Skeleton;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bones")
	TArray<FBFBossHitReactionChain> Chains;

	// Carries the chains' BodyShare and BodySag.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bones")
	FName BodyBone;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bones")
	TArray<FBFBossHitReactionLeg> Legs;

	// Multiplies every distance.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Motion", meta = (ClampMin = 0.0))
	float StrengthScale = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Motion", meta = (ClampMin = 0.1, Units = "Hz"))
	float SpringFrequency = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Motion", meta = (ClampMin = 0.0, ClampMax = 0.99))
	float SpringDampingRatio = 0.45f;

	// Hits that follow each other push a part no farther than this many of its Medium distances.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Motion", meta = (ClampMin = 1.0))
	float MaxStackedHits = 1.3f;

	// The parts that move an attack's hit shapes or the source of its fire stop flinching over this long before the attack can hit.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attacks", meta = (ClampMin = 0.0, Units = "s"))
	float AttackFadeSeconds = 0.1f;

	// On, the lock-on camera and the reticle go along with the flinch of the point they are on.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On")
	bool bLockOnFollowsFlinch = false;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
