#pragma once

#include "Engine/DataAsset.h"
#include "BFBossLocomotionSettings.generated.h"

class UAnimMontage;

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossLocomotionSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> WalkMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> TurnLeftMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> TurnRightMontage;

	// Smaller turns (the 45-degree clips). Used up to TurnSmallMaxAngle; the turns above play TurnLeft/RightMontage.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> TurnSmallLeftMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> TurnSmallRightMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Turn", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float TurnStartAngle = 45.f;

	// A turn of at most this angle plays the small turn montage of its side, a larger one the 90-degree montage.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Turn", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float TurnSmallMaxAngle = 60.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Turn", meta = (ClampMin = 0.0, Units = "s"))
	float TurnInterruptibleBeforeEnd = 0.75f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Turn")
	FName TurnWarpTargetName = TEXT("BossTurn");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Turn", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float TurnWarpMaxAngle = 180.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Walk", meta = (ClampMin = 0.0, Units = "deg/s"))
	float WalkSteeringRate = 30.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Walk", meta = (ClampMin = 0.0, Units = "s"))
	float WalkBlendOut = 0.4f;

	// How far the walk still carries the boss after it ends. The walk ends this much before the stop distance.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Walk", meta = (ClampMin = 0.0, Units = "cm"))
	float WalkStopTravel = 0.f;
};
