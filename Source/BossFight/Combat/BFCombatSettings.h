#pragma once

#include "Engine/DataAsset.h"
#include "BFCombatSettings.generated.h"

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFCombatSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input Buffer", meta = (ClampMin = 0.0, Units = "s"))
	float InputBufferSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack Turn", meta = (ClampMin = 0.0, Units = "deg/s"))
	float AttackTurnRateYaw = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sweep", meta = (ClampMin = 0.0, Units = "cm"))
	float SweepSubdivisionDistance = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sweep", meta = (ClampMin = 1))
	int32 MaxSweepSubdivisions = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cheat")
	bool bWaiveStaminaCost = false;
};
