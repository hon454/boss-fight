#pragma once

#include "Engine/DataAsset.h"
#include "BFHealthBarSettings.generated.h"

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFHealthBarSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Size", meta = (ClampMin = 0.0))
	float LengthPerPoint = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Size", meta = (ClampMin = 0.0))
	float BarHeight = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Size", meta = (ClampMin = 0.0))
	float MaxBarLength = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delayed Fill", meta = (ClampMin = 0.0, Units = "s"))
	float DelayedHoldSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delayed Fill", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float DelayedDrainPerSecond = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fill", meta = (ClampMin = 0.0, Units = "s"))
	float FillRiseSmoothingSeconds = 0.f;
};
