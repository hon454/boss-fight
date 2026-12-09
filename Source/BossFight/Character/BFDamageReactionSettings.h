#pragma once

#include "Engine/DataAsset.h"
#include "BFDamageReactionSettings.generated.h"

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFDamageReactionSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Direction", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float HitDirectionFrontLimit = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Direction", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float HitDirectionBackLimit = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death", meta = (ClampMin = 0.0, Units = "s"))
	float RespawnDelaySeconds = 0.f;
};
