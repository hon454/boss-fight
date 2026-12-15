#pragma once

#include "Core/CameraNode.h"
#include "BFLockOnLimitCameraNode.generated.h"

UCLASS(meta = (DisplayName = "BF Lock-On Limit", CameraNodeCategories = "Framing"))
class UBFLockOnLimitCameraNode : public UCameraNode
{
	GENERATED_BODY()

public:
	// Share of the framing node's pitch change, away from the control pitch, that is kept.
	UPROPERTY(EditAnywhere, Category = "Pitch", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float FollowFraction = 1.f;

	// Up is positive. The lower limit is the free camera's PitchMin.
	UPROPERTY(EditAnywhere, Category = "Pitch", meta = (ClampMin = -89.0, ClampMax = 89.0, Units = "deg"))
	float MaxPitchDegrees = 89.f;

	// Share of the player capsule's height that stays on screen. 0 turns the check off.
	UPROPERTY(EditAnywhere, Category = "Pitch", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float MinPlayerVisibleFraction = 0.f;

	// Damping of the held yaw toward the framing node's yaw while the point is outside the yaw dead zone.
	UPROPERTY(EditAnywhere, Category = "Yaw", meta = (ClampMin = 0.0))
	float YawDampingFactor = 0.f;

	// YawDampingFactor when the point is beyond the lock-on yaw dead zone's far distance. Between the dead zone distances it is linear. 0 keeps YawDampingFactor at every distance.
	UPROPERTY(EditAnywhere, Category = "Yaw", meta = (ClampMin = 0.0))
	float YawDampingFactorFar = 0.f;

	// 0 turns the cap off.
	UPROPERTY(EditAnywhere, Category = "Yaw", meta = (ClampMin = 0.0, Units = "deg"))
	float MaxYawDegreesPerSecond = 0.f;

	// Cap at or within the lock-on yaw dead zone's close distance. Toward the far distance it moves linearly to MaxYawDegreesPerSecond, or rises without bound when that is 0. 0 turns this cap off.
	UPROPERTY(EditAnywhere, Category = "Yaw", meta = (ClampMin = 0.0, Units = "deg"))
	float MaxYawDegreesPerSecondClose = 0.f;

	// Time over which the yaw damping rises to full after the point leaves the dead zone. 0 turns the ramp off.
	UPROPERTY(EditAnywhere, Category = "Yaw", meta = (ClampMin = 0.0, Units = "s"))
	float YawReengageSeconds = 0.f;

protected:
	virtual FCameraNodeEvaluatorPtr OnBuildEvaluator(FCameraNodeEvaluatorBuilder& Builder) const override;
};
