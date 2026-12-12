#pragma once

#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "BFBossPatternSet.generated.h"

class UBFBossAttackDefinition;

USTRUCT(BlueprintType)
struct FBFBossPattern
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pattern")
	FName Name;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pattern")
	TObjectPtr<const UBFBossAttackDefinition> Attack;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pattern", meta = (ClampMin = 0.0, Units = "cm"))
	float MinDistance = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pattern", meta = (ClampMin = 0.0, Units = "cm"))
	float MaxDistance = 1000.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pattern", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float MinAngle = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pattern", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float MaxAngle = 45.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pattern", meta = (ClampMin = 0.0, Units = "s"))
	float Cooldown = 0.f;

	// How long the target must stay inside this pattern's distance and angle range before the pattern can be chosen.
	// Leaving the range starts the count again from 0. 0 makes the pattern a candidate as soon as the target is in range.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pattern", meta = (ClampMin = 0.0, Units = "s"))
	float MinDwellSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pattern", meta = (ClampMin = 0.0))
	float Weight = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pattern")
	TMap<FGameplayTag, float> TargetTagWeightMultipliers;
};

// The patterns one phase chooses from. The boss StateTree passes a set to its Engage subtree as a parameter.
UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossPatternSet : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Patterns")
	TArray<FBFBossPattern> Patterns;

	const FBFBossPattern* FindPattern(FName PatternName) const
	{
		return Patterns.FindByPredicate([PatternName](const FBFBossPattern& Pattern) { return Pattern.Name == PatternName; });
	}
};
