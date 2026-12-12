#pragma once

#include "Engine/DataAsset.h"
#include "BFBossCombatSettings.generated.h"

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossCombatSettings : public UDataAsset
{
	GENERATED_BODY()

public:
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
