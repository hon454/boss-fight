#pragma once

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "BFWeaponDefinition.generated.h"

class UBFAttackDefinition;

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
};
