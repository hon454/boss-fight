#pragma once

#include "Character/BFLocomotionGait.h"
#include "Character/BFPlayerMovementRules.h"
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

USTRUCT(BlueprintType)
struct FBFTurnInPlaceClip
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Turn In Place")
	TObjectPtr<UAnimSequence> Clip;

	// The time in the clip at which its root has finished the turn. The body is turned by then, and the rest of the clip settles.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Turn In Place", meta = (ClampMin = 0.0, Units = "s"))
	float TurnEndSeconds = 0.f;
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

	// A locked-on body that stands turns to the lock-on point only when it is at least this far off it.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On Turn In Place", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float TurnInPlaceAngle = 0.f;

	// A turn of 90 degrees or less takes this long, one of 180 degrees HalfTurnSeconds, and one in between a time in between.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On Turn In Place", meta = (ClampMin = 0.0, Units = "s"))
	float QuarterTurnSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On Turn In Place", meta = (ClampMin = 0.0, Units = "s"))
	float HalfTurnSeconds = 0.f;

	// The whole step with its settling. No other turn starts before it ends.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On Turn In Place", meta = (ClampMin = 0.0, Units = "s"))
	float TurnInPlaceClipSeconds = 0.f;

	// From the start of the braking after a sprint.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On Turn In Place", meta = (ClampMin = 0.0, Units = "s"))
	float SprintStopTurnDelaySeconds = 0.f;

	// The half turn clips play from this angle on.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On Turn In Place", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float HalfTurnClipAngle = 0.f;

	// A step of a body that still moves. A step of a standing body starts in the standing pose and needs no blend.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On Turn In Place", meta = (ClampMin = 0.0, Units = "s"))
	float TurnInPlaceBlendInSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On Turn In Place", meta = (ClampMin = 0.0, Units = "s"))
	float TurnInPlaceBlendOutSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On Turn In Place")
	FBFTurnInPlaceClip QuarterTurnLeft;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On Turn In Place")
	FBFTurnInPlaceClip QuarterTurnRight;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On Turn In Place")
	FBFTurnInPlaceClip HalfTurnLeft;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On Turn In Place")
	FBFTurnInPlaceClip HalfTurnRight;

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
	FBFTurnInPlaceSettings GetTurnInPlaceSettings() const;
	const FBFTurnInPlaceClip& GetTurnInPlaceClip(const FBFTurnInPlace& Turn) const;
};
