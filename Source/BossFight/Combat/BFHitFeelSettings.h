#pragma once

#include "Combat/BFAttackDefinition.h"
#include "Engine/DataAsset.h"
#include "BFHitFeelSettings.generated.h"

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFHitFeelSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	float GetHitStopSeconds(EBFAttackWeight Weight) const;
	FVector GetHitShakeOffset(const FVector& Direction, float ElapsedSeconds, float DurationSeconds) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Stop", meta = (ForceUnits = "s"))
	TMap<EBFAttackWeight, float> HitStopSeconds;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Stop", meta = (ClampMin = 0.001, ClampMax = 1.0))
	float HitStopTimeDilation = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Shake", meta = (ClampMin = 0.0, Units = "cm"))
	float HitShakeAmplitude = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Shake", meta = (ClampMin = 0.0, Units = "Hz"))
	float HitShakeFrequency = 0.f;
};
