#pragma once

#include "CoreMinimal.h"
#include "Combat/BFBoneSweepShape.h"

struct FBFBoneSweepSegment
{
	FVector Start = FVector::ZeroVector;
	FVector End = FVector::ZeroVector;
};

struct FBFBoneSweepStep
{
	int32 ShapeIndex = INDEX_NONE;
	FVector Start = FVector::ZeroVector;
	FVector End = FVector::ZeroVector;
	FQuat Rotation = FQuat::Identity;
	float Radius = 0.f;
	float HalfHeight = 0.f;
	float StartPosition = 0.f;
	float EndPosition = 0.f;
};

namespace BFBoneSweepRules
{
	BOSSFIGHT_API FVector GetCenter(const FBFBoneSweepSegment& Segment);
	BOSSFIGHT_API float GetHalfHeight(const FBFBoneSweepSegment& Segment, float Radius);
	BOSSFIGHT_API FQuat GetRotation(const FBFBoneSweepSegment& Segment);
	BOSSFIGHT_API float GetMaxTravel(TConstArrayView<FBFBoneSweepSegment> From, TConstArrayView<FBFBoneSweepSegment> To);
	BOSSFIGHT_API TArray<FBFBoneSweepStep> MakeSweepSteps(TFunctionRef<TArray<FBFBoneSweepSegment>(float Position)> SegmentsAt, const FFloatInterval& Interval, TConstArrayView<float> Radii,
		float SubdivisionDistance, int32 MaxSubdivisions);
	// WindowIndex counts the hit windows opened in one activation, from 0. A window without a list, or with an empty one, sweeps DefaultShapes.
	BOSSFIGHT_API TConstArrayView<FBFBoneSweepShape> SelectWindowShapes(TConstArrayView<FBFBoneSweepShape> DefaultShapes, TConstArrayView<FBFBoneSweepShapeList> WindowShapes, int32 WindowIndex);
}
