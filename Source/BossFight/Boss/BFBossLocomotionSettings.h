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

	// The boss is in the air while all of these are higher than AirborneFootHeight.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fall")
	TArray<FName> FootBones = { TEXT("MetaCarpals_l"), TEXT("MetaCarpals_r"), TEXT("Ball_l"), TEXT("Ball_r") };

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fall", meta = (ClampMin = 0.0, Units = "cm"))
	float AirborneFootHeight = 100.f;

	// The bone whose height falls by gravity.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fall")
	FName BodyBone = TEXT("Pelvis");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fall", meta = (ClampMin = 0.1))
	float DeathFallGravityScale = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fall", meta = (ClampMin = 0.0, Units = "cm/s"))
	float DeathFallMaxRiseSpeed = 800.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fall", meta = (ClampMin = 0.0, Units = "cm/s"))
	float DeathFallMaxGlideSpeed = 2000.f;

	// The boss keeps the ground speed of its jump and loses this much of it per second.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fall", meta = (ClampMin = 0.0, Units = "CentimetersPerSecondSquared"))
	float DeathFallGlideDeceleration = 1300.f;
};
