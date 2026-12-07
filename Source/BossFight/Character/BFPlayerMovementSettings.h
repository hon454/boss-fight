#pragma once

#include "Character/BFLocomotionGait.h"
#include "Engine/DataAsset.h"
#include "BFPlayerMovementSettings.generated.h"

class UAnimSequence;

USTRUCT(BlueprintType)
struct FBFLocomotionStopSettings
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stop")
	TObjectPtr<UAnimSequence> Clip;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stop", meta = (ClampMin = 0.0, Units = "cm/s^2"))
	float BrakingDeceleration = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stop", meta = (ClampMin = 0.0))
	float BrakingFriction = 0.f;
};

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

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dodge Roll", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float LockOnDodgeRollForwardLimit = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dodge Roll", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float LockOnDodgeRollSideLimit = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dodge Roll", meta = (ClampMin = 0.0, Units = "deg/s"))
	float LockOnDodgeRollTurnRateYaw = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On Strafe", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float LockOnStrafeSideClipAngle = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On Strafe", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float LockOnStrafeBackClipAngle = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On Strafe", meta = (ClampMin = 0.0, ClampMax = 45.0, Units = "deg"))
	float LockOnStrafeClipHysteresis = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Locomotion", meta = (ClampMin = 0.0, Units = "cm/s"))
	float MoveSpeedThreshold = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Locomotion", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float MoveStartPosition = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Locomotion", meta = (ClampMin = 0.0, Units = "s"))
	float IdleToMoveBlendSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Locomotion", meta = (ClampMin = 0.0, Units = "s"))
	float MoveToIdleBlendSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stop", meta = (ClampMin = 0.0, Units = "cm/s"))
	float StopSpeedThreshold = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stop", meta = (ClampMin = 0.0, Units = "s"))
	float MoveToStopBlendSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stop", meta = (ClampMin = 0.0, Units = "s"))
	float StopToMoveBlendSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stop", meta = (ClampMin = 0.0, Units = "s"))
	float StopToIdleBlendSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stop")
	FBFLocomotionStopSettings WalkStop;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stop")
	FBFLocomotionStopSettings RunStop;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stop")
	FBFLocomotionStopSettings SprintStop;

	const FBFLocomotionStopSettings& GetStopSettings(EBFLocomotionGait Gait) const;
};
