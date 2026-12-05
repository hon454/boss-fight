#pragma once

#include "CoreMinimal.h"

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

namespace BFLockOnTargeting
{
	BOSSFIGHT_API int32 SelectTarget(const FBFLockOnQuery& Query, TConstArrayView<FVector> PointLocations);
	BOSSFIGHT_API bool IsBeyondBreakDistance(const FVector& PlayerLocation, const FVector& PointLocation, float BreakDistance);
	BOSSFIGHT_API float TurnYawToward(float CurrentYaw, float TargetYaw, float TurnSpeed, float DeltaSeconds);

	BOSSFIGHT_API const USkeletalMeshComponent* FindPointMesh(const AActor& Target, FName PointName);
	BOSSFIGHT_API FVector GetPointLocation(const AActor& Target, FName PointName);
}
