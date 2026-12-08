#pragma once

#include "Combat/BFWeaponDefinition.h"
#include "Engine/HitResult.h"
#include "UObject/ObjectKey.h"

class AActor;

struct FBFHitSweepStep
{
	FVector Start = FVector::ZeroVector;
	FVector End = FVector::ZeroVector;
	FQuat Rotation = FQuat::Identity;
	float StartPosition = 0.f;
	float EndPosition = 0.f;
};

namespace BFHitDetectionRules
{
	BOSSFIGHT_API int32 CountSweepSubdivisions(float TipTravel, float SubdivisionDistance, int32 MaxSubdivisions);
	BOSSFIGHT_API TOptional<FFloatInterval> ClipToHitWindow(float PreviousPosition, float CurrentPosition, float WindowStart, float WindowEnd);
	BOSSFIGHT_API FVector GetShapeCenter(const FBFWeaponSweepShape& Shape);
	BOSSFIGHT_API float GetCapsuleHalfHeight(const FBFWeaponSweepShape& Shape);
	BOSSFIGHT_API FQuat GetCapsuleRotation(const FBFWeaponSweepShape& Shape, const FQuat& WeaponRotation);
	BOSSFIGHT_API TArray<FBFHitSweepStep> MakeSweepSteps(TFunctionRef<FTransform(float Position)> WeaponPoseAt, const FFloatInterval& Interval, const FBFWeaponSweepShape& Shape, float SubdivisionDistance, int32 MaxSubdivisions);
	BOSSFIGHT_API TArray<FHitResult> SelectNewHits(TConstArrayView<FHitResult> Hits, const TSet<TObjectKey<AActor>>& AlreadyHit, const AActor* Self);
}
