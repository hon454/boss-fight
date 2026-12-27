#pragma once

#include "CoreMinimal.h"

struct FBFLockOnPitchQuery
{
	double ControlPitch = 0.0;
	double FramedPitch = 0.0;
	double Yaw = 0.0;
	double FollowFraction = 1.0;
	double MinPitch = -89.0;
	double MaxPitch = 89.0;
	double MinPlayerVisibleFraction = 0.0;
	FVector CameraLocation = FVector::ZeroVector;
	double VerticalHalfTan = 1.0;
	FVector CapsuleBottom = FVector::ZeroVector;
	FVector CapsuleTop = FVector::ZeroVector;
};

struct FBFLockOnYawStepQuery
{
	double HeldYaw = 0.0;
	double FramedYaw = 0.0;
	double DampingFactor = 0.0;
	double MaxDegreesPerSecond = 0.0;
	double LeadDegreesPerSecond = 0.0;
	double Engagement = 1.0;
	double DeltaSeconds = 0.0;
};

namespace BFLockOnCameraRules
{
	BOSSFIGHT_API double GetVisibleFraction(const FVector& CameraLocation, const FRotator& Rotation, double VerticalHalfTan, const FVector& Bottom, const FVector& Top);
	BOSSFIGHT_API double SolvePitch(const FBFLockOnPitchQuery& Query);
	// Swings the camera down around the player at the same distance. A camera that is already as low as MaxElevationDegrees stays.
	BOSSFIGHT_API FVector LowerCamera(const FVector& PlayerCentre, const FVector& CameraLocation, double MaxElevationDegrees, double Alpha);
	BOSSFIGHT_API double GetRaisedAlpha(double PointHeight, double StartHeight, double FullHeight);
	BOSSFIGHT_API double StepRaisedAlpha(double HeldAlpha, double WantedAlpha, double DampingFactor, double DeltaSeconds);
	BOSSFIGHT_API TOptional<double> GetScreenX(const FVector& CameraLocation, const FRotator& Rotation, double HorizontalHalfTan, const FVector& Point);
	BOSSFIGHT_API double StepHeldYaw(const FBFLockOnYawStepQuery& Query);
	BOSSFIGHT_API double GetEngagement(double SecondsOutside, double ReengageSeconds);
	BOSSFIGHT_API double GetYawRateCap(double CloseCap, double FarCap, double FarAlpha);
}
