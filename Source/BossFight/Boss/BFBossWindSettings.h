#pragma once

#include "Boss/BFBossWind.h"
#include "Engine/DataAsset.h"
#include "BFBossWindSettings.generated.h"

class UMaterialParameterCollection;

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossWindSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	// Everything the wind does, and the sand that drifts without it, goes with this. 0 turns all of it off.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wind", meta = (ClampMin = 0.0, ClampMax = 3.0))
	float Strength = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wind")
	FBFBossWindWave Wave;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wind")
	FBFBossWindHeight Height;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wind")
	FBFBossWindShape WingBeat;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wind")
	FBFBossWindShape Landing;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wind")
	FBFBossWindShape Roar;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wind")
	FBFBossWindShape Dive;

	// Where the materials and the particles read the gusts.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wind")
	TObjectPtr<UMaterialParameterCollection> Collection;

	const FBFBossWindShape& GetShape(EBFBossWind Kind) const;
};
