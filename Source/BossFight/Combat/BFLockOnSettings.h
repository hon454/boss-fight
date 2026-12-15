#pragma once

#include "Combat/BFLockOnTargeting.h"
#include "Engine/DataAsset.h"
#include "BFLockOnSettings.generated.h"

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFLockOnSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	FBFLockOnSwitchInputSettings GetSwitchInputSettings() const;
	FBFLockOnYawDeadZoneSettings GetYawDeadZoneSettings() const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Acquire", meta = (ClampMin = 0.0, Units = "cm"))
	float MaxDistance = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Acquire", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float MaxViewAngleDegrees = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Release", meta = (ClampMin = 0.0, Units = "cm"))
	float BreakDistance = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Facing", meta = (ClampMin = 0.0))
	float YawTurnSpeed = 0.f;

	// YawTurnSpeed beyond YawDeadZoneFarDistance. Between the dead zone distances it is linear. 0 keeps YawTurnSpeed at every distance.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Facing", meta = (ClampMin = 0.0))
	float YawTurnSpeedFar = 0.f;

	// Share of the player's orbit rate around the point that the yaw turns by ahead of the damping, beyond YawDeadZoneFarDistance. Between the dead zone distances it is linear from 0. 0 turns the lead off.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Facing", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float YawLeadFractionFar = 0.f;

	// Degrees per second squared by which the control yaw and the lock-on camera yaw may speed up. Slowing down is not limited. 0 turns the limit off.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Facing", meta = (ClampMin = 0.0))
	float YawMaxAcceleration = 0.f;

	// Fastest turn of the control yaw, the movement basis. The camera yaw has its own cap. 0 turns the cap off.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Facing", meta = (ClampMin = 0.0, Units = "deg"))
	float YawMaxDegreesPerSecond = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Facing", meta = (ClampMin = 0.0, Units = "cm"))
	float MinFacingHorizontalDistance = 0.f;

	// Horizontal screen position, 0 to 1, the yaw dead zone is centred on.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Facing|Yaw Dead Zone", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float YawDeadZoneCenterX = 0.5f;

	// Half width of the yaw dead zone, as a share of the screen width, when the point is within YawDeadZoneCloseDistance.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Facing|Yaw Dead Zone", meta = (ClampMin = 0.0, ClampMax = 0.5))
	float YawDeadZoneCloseHalfWidth = 0.f;

	// Half width of the yaw dead zone beyond YawDeadZoneFarDistance. Between the two distances it is linear.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Facing|Yaw Dead Zone", meta = (ClampMin = 0.0, ClampMax = 0.5))
	float YawDeadZoneFarHalfWidth = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Facing|Yaw Dead Zone", meta = (ClampMin = 0.0, Units = "cm"))
	float YawDeadZoneCloseDistance = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Facing|Yaw Dead Zone", meta = (ClampMin = 0.0, Units = "cm"))
	float YawDeadZoneFarDistance = 0.f;

	// Width, as a share of the screen width, of the band outside the dead zone over which the camera's turn speed rises from zero to full.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Facing|Yaw Dead Zone", meta = (ClampMin = 0.0, ClampMax = 0.5))
	float YawDeadZoneSoftWidth = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Switch", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float SwitchStickThreshold = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Switch", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float SwitchStickRearmThreshold = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Switch", meta = (ClampMin = 0.0, Units = "deg"))
	float SwitchMouseYawDegrees = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Switch", meta = (ClampMin = 0.0, Units = "s"))
	float SwitchMouseWindowSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Switch", meta = (ClampMin = 0.0, Units = "s"))
	float SwitchIntervalSeconds = 0.f;
};
