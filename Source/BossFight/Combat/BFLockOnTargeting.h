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

	BOSSFIGHT_API int32 SelectSwitchPoint(const FBFLockOnSwitchQuery& Query, TConstArrayView<FVector> PointLocations, int32 CurrentIndex, EBFLockOnSwitchDirection Direction);

	BOSSFIGHT_API FBFLockOnSwitchInputResult EvaluateStickSwitchInput(FBFLockOnSwitchInputState& State, const FBFLockOnSwitchInputSettings& Settings, float StickX, double Now);
	BOSSFIGHT_API FBFLockOnSwitchInputResult EvaluateMouseSwitchInput(FBFLockOnSwitchInputState& State, const FBFLockOnSwitchInputSettings& Settings, float YawDegrees, double Now);
	BOSSFIGHT_API void MarkSwitched(FBFLockOnSwitchInputState& State, double Now);

	BOSSFIGHT_API const USkeletalMeshComponent* FindPointMesh(const AActor& Target, FName BoneName);
	BOSSFIGHT_API bool IsMissingBone(const AActor& Target, FName BoneName);
	BOSSFIGHT_API FVector GetPointLocation(const AActor& Target, FName BoneName);
	BOSSFIGHT_API FVector ResolvePointLocation(const AActor& Target, FName BoneName, TSet<TPair<FObjectKey, FName>>& WarnedMissingBones);
}
