#pragma once

#include "Engine/DataAsset.h"
#include "BFBossWoundSettings.generated.h"

USTRUCT(BlueprintType)
struct FBFBossWoundStage
{
	GENERATED_BODY()

	// The stage shows while the boss has less than this share of its max HP.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wounds", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float HPFraction = 0.f;

	// What WoundParameter gets: 0 is whole, 1 is every wound of the texture. The material knows two stages, and they end at 0.5 and at 1. It reads
	// the values between them as the way from one to the next, so a stage at another value would stay half open.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wounds", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Wounds = 0.f;
};

// How a boss shows the HP it has lost, and how its eyes go out when it dies. The boss's material draws both.
UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossWoundSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wounds")
	TArray<FBFBossWoundStage> Stages;

	// From one stage to another.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wounds", meta = (ClampMin = 0.0, Units = "s"))
	float RevealSeconds = 0.f;

	// A scalar parameter of the material in custom primitive data.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wounds")
	FName WoundParameter;

	// From the moment of death.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Eyes", meta = (ClampMin = 0.0, Units = "s"))
	float EyesOutSeconds = 0.f;

	// A scalar parameter of the material in custom primitive data: 0 is alive, 1 has no light left.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Eyes")
	FName EyesOutParameter;
};
