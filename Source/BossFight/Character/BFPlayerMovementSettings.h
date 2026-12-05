#pragma once

#include "Engine/DataAsset.h"
#include "BFPlayerMovementSettings.generated.h"

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFPlayerMovementSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = 0.0, Units = "cm/s"))
	float WalkSpeed = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = 0.0, Units = "cm/s"))
	float RunSpeed = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = 0.0, Units = "cm/s"))
	float SprintSpeed = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = 0.0, Units = "cm/s"))
	float LockOnWalkSpeed = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = 0.0, Units = "cm/s"))
	float LockOnRunSpeed = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Acceleration", meta = (ClampMin = 0.0, Units = "cm/s^2"))
	float MaxAcceleration = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Acceleration", meta = (ClampMin = 0.0, Units = "cm/s^2"))
	float BrakingDecelerationWalking = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Acceleration", meta = (ClampMin = 0.0))
	float BrakingFriction = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Acceleration", meta = (ClampMin = 0.0, Units = "cm/s^2"))
	float DodgeBrakingDeceleration = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Acceleration", meta = (ClampMin = 0.0))
	float DodgeBrakingFriction = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float WalkInputThreshold = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rotation", meta = (ClampMin = 0.0, Units = "deg/s"))
	float RotationRateYaw = 0.f;
};
