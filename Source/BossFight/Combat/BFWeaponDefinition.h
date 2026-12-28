#pragma once

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "BFWeaponDefinition.generated.h"

class UBFAttackDefinition;
class UMaterialInterface;

USTRUCT(BlueprintType)
struct FBFWeaponSweepShape
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sweep", meta = (Units = "cm"))
	FVector Start = FVector::ZeroVector;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sweep", meta = (Units = "cm"))
	FVector End = FVector::ZeroVector;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sweep", meta = (ClampMin = 0.0, Units = "cm"))
	float Radius = 0.f;
};

// The pale sheet the blade leaves while it swings (UBFSwordTrailComponent). It runs between the sweep shape's Start and End.
USTRUCT(BlueprintType)
struct FBFWeaponTrail
{
	GENERATED_BODY()

	// Translucent material for a mesh: vertex color is the sheet color and strength, UV U is age (0 newest, 1 at Lifetime),
	// UV V runs from the hilt (0) to the tip (1).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail")
	TObjectPtr<UMaterialInterface> Material;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail")
	FLinearColor Color = FLinearColor(0.55f, 0.52f, 0.46f, 0.45f);

	// How long a part of the sheet stays after the blade has passed it.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail", meta = (ClampMin = 0.01, Units = "s"))
	float Lifetime = 0.12f;

	// How far the sheet reaches past the sweep shape's end, along the blade. Only the trail uses it; hits keep the sweep shape.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail", meta = (ClampMin = 0, Units = "cm"))
	float TipExtension = 10.f;

	// The sheet is split so the blade turns at most this much between two of its edges.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail", meta = (ClampMin = 0.5, Units = "deg"))
	float MaxStepDegrees = 4.f;
};

// The blood that stays on the blade after a cut (UBFWeaponBloodComponent).
USTRUCT(BlueprintType)
struct FBFWeaponBlood
{
	GENERATED_BODY()

	// A scalar parameter of the weapon mesh's material in custom primitive data: 0 is clean, 1 is fresh. None leaves the blade clean.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blood")
	FName AmountParameter;

	// From fresh to clean. The next cut starts it anew.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blood", meta = (ClampMin = 0.0, Units = "s"))
	float FadeSeconds = 0.f;
};

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFWeaponDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	const UBFAttackDefinition* FindFirstAttack(const FGameplayTag& InputTag) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Abilities", meta = (TitleProperty = "InputTag"))
	TArray<FBFAbilityGrant> Abilities;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attacks", meta = (Categories = "InputTag"))
	TMap<FGameplayTag, TObjectPtr<const UBFAttackDefinition>> FirstAttacks;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sweep")
	FBFWeaponSweepShape SweepShape;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail")
	FBFWeaponTrail Trail;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blood")
	FBFWeaponBlood Blood;
};
