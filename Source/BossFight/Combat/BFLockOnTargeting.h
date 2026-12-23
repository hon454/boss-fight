#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectKey.h"

class AActor;
class USkeletalMeshComponent;

struct FBFLockOnQuery
{
	FVector PlayerLocation = FVector::ZeroVector;
	FVector ViewLocation = FVector::ZeroVector;
	FVector ViewDirection = FVector::ForwardVector;
	float MaxDistance = 0.f;
	float MaxViewAngleDegrees = 0.f;
};

struct FBFLockOnSwitchQuery
{
	FVector PlayerLocation = FVector::ZeroVector;
	FVector ViewLocation = FVector::ZeroVector;
	FRotator ViewRotation = FRotator::ZeroRotator;
	float MaxDistance = 0.f;
};

enum class EBFLockOnSwitchDirection : int8
{
	Left = -1,
	None = 0,
	Right = 1
};

struct FBFLockOnSwitchInputSettings
{
	float StickThreshold = 0.f;
	float StickRearmThreshold = 0.f;
	float MouseYawDegrees = 0.f;
	float MouseWindowSeconds = 0.f;
	float IntervalSeconds = 0.f;
};

struct FBFLockOnMouseSwitchSample
{
	double Time = 0.0;
	float YawDegrees = 0.f;
};

struct FBFLockOnSwitchInputState
{
	TOptional<double> LastSwitchTime;
	bool bStickArmed = true;
	TArray<FBFLockOnMouseSwitchSample> MouseSamples;
};

struct FBFLockOnYawDeadZoneSettings
{
	float CenterX = 0.5f;
	float CloseHalfWidth = 0.f;
	float FarHalfWidth = 0.f;
	float CloseDistance = 0.f;
	float FarDistance = 0.f;
	float SoftWidth = 0.f;
};

struct FBFLockOnControlYawQuery
{
	float CurrentYaw = 0.f;
	TOptional<float> FacingYaw;
	TOptional<double> PointScreenX;
	float DeadZoneCenterX = 0.5f;
	float DeadZoneHalfWidth = 0.f;
	float DeadZoneSoftWidth = 0.f;
	float TurnSpeed = 0.f;
	float LeadDegreesPerSecond = 0.f;
	float DeltaSeconds = 0.f;
};

struct FBFLockOnSwitchInputResult
{
	EBFLockOnSwitchDirection Direction = EBFLockOnSwitchDirection::None;
	bool bBlockedByInterval = false;
};

namespace BFLockOnTargeting
{
	BOSSFIGHT_API int32 SelectTarget(const FBFLockOnQuery& Query, TConstArrayView<FVector> PointLocations);
	BOSSFIGHT_API bool IsBeyondBreakDistance(const FVector& PlayerLocation, const FVector& PointLocation, float BreakDistance);
	BOSSFIGHT_API TOptional<float> GetFacingYaw(const FVector& PlayerLocation, const FVector& PointLocation, float MinHorizontalDistance);
	BOSSFIGHT_API float TurnYawToward(float CurrentYaw, float TargetYaw, float TurnSpeed, float DeltaSeconds);

	BOSSFIGHT_API float GetYawDeadZoneFarAlpha(const FBFLockOnYawDeadZoneSettings& Settings, float HorizontalDistance);
	BOSSFIGHT_API float GetYawDeadZoneHalfWidth(const FBFLockOnYawDeadZoneSettings& Settings, float HorizontalDistance);
	BOSSFIGHT_API float BlendTowardFar(float CloseValue, float FarValue, float FarAlpha);
	BOSSFIGHT_API float GetOrbitYawRate(const FVector& PlayerLocation, const FVector& PlayerVelocity, const FVector& PointLocation);
	BOSSFIGHT_API float LimitYawRate(float DesiredRate, float PreviousRate, float MaxAcceleration, float MaxRate, float DeltaSeconds);
	BOSSFIGHT_API bool IsInsideYawDeadZone(double ScreenX, float CenterX, float HalfWidth);
	BOSSFIGHT_API float GetYawDeadZoneEngagement(double ScreenX, float CenterX, float HalfWidth, float SoftWidth);
	// The same for a point that may have no place on the screen. One behind the camera is as far outside as a point can be.
	BOSSFIGHT_API float GetYawDeadZoneEngagement(const TOptional<double>& ScreenX, float CenterX, float HalfWidth, float SoftWidth);
	BOSSFIGHT_API float StepControlYaw(const FBFLockOnControlYawQuery& Query);

	BOSSFIGHT_API int32 SelectSwitchPoint(const FBFLockOnSwitchQuery& Query, TConstArrayView<FVector> PointLocations, int32 CurrentIndex, EBFLockOnSwitchDirection Direction);

	BOSSFIGHT_API FBFLockOnSwitchInputResult EvaluateStickSwitchInput(FBFLockOnSwitchInputState& State, const FBFLockOnSwitchInputSettings& Settings, float StickX, double Now);
	BOSSFIGHT_API FBFLockOnSwitchInputResult EvaluateMouseSwitchInput(FBFLockOnSwitchInputState& State, const FBFLockOnSwitchInputSettings& Settings, float YawDegrees, double Now);
	BOSSFIGHT_API void MarkSwitched(FBFLockOnSwitchInputState& State, double Now);

	BOSSFIGHT_API const USkeletalMeshComponent* FindPointMesh(const AActor& Target, FName BoneName);
	BOSSFIGHT_API bool IsMissingBone(const AActor& Target, FName BoneName);
	BOSSFIGHT_API FVector GetPointLocation(const AActor& Target, FName BoneName);
	BOSSFIGHT_API FVector ResolvePointLocation(const AActor& Target, FName BoneName, TSet<TPair<FObjectKey, FName>>& WarnedMissingBones);
}
