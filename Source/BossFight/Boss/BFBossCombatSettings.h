#pragma once

#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "BFBossCombatSettings.generated.h"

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

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pattern", meta = (ClampMin = 0.0))
	float Weight = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pattern")
	TMap<FGameplayTag, float> TargetTagWeightMultipliers;
};

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossCombatSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Patterns")
	TArray<FBFBossPattern> Patterns;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Approach", meta = (ClampMin = 0.0, Units = "cm"))
	float ApproachStopDistance = 985.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Approach", meta = (ClampMin = 0.0, Units = "cm"))
	float ApproachStartDistance = 1232.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Approach", meta = (ClampMin = 0.0, Units = "cm"))
	float ApproachStopTravel = 127.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recover", meta = (ClampMin = 0.0, Units = "s"))
	float ReselectSeconds = 0.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recover", meta = (ClampMin = 0.0, Units = "s"))
	float RecoverMinSeconds = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recover", meta = (ClampMin = 0.0, Units = "s"))
	float RecoverMaxSeconds = 2.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Random")
	int32 RandomSeed = 0;
};
