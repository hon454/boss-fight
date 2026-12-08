#include "Combat/BFHitDetectionRules.h"

#include "GameFramework/Actor.h"

namespace BFHitDetectionRules
{
	int32 CountSweepSubdivisions(float TipTravel, float SubdivisionDistance, int32 MaxSubdivisions)
	{
		const int32 Max = FMath::Max(MaxSubdivisions, 1);
		if (SubdivisionDistance <= UE_KINDA_SMALL_NUMBER)
		{
			return Max;
		}
		return FMath::Clamp(FMath::CeilToInt32(TipTravel / SubdivisionDistance), 1, Max);
	}

	TOptional<FFloatInterval> ClipToHitWindow(float PreviousPosition, float CurrentPosition, float WindowStart, float WindowEnd)
	{
		const float Start = FMath::Max(PreviousPosition, WindowStart);
		const float End = FMath::Min(CurrentPosition, WindowEnd);
		if (End < Start)
		{
			return TOptional<FFloatInterval>();
		}
		return FFloatInterval(Start, End);
	}

	FVector GetShapeCenter(const FBFWeaponSweepShape& Shape)
	{
		return (Shape.Start + Shape.End) * 0.5;
	}

	float GetCapsuleHalfHeight(const FBFWeaponSweepShape& Shape)
	{
		return static_cast<float>(FVector::Dist(Shape.Start, Shape.End)) * 0.5f + Shape.Radius;
	}

	FQuat GetCapsuleRotation(const FBFWeaponSweepShape& Shape, const FQuat& WeaponRotation)
	{
		const FVector Axis = (Shape.End - Shape.Start).GetSafeNormal();
		if (Axis.IsNearlyZero())
		{
			return WeaponRotation;
		}
		return WeaponRotation * FQuat::FindBetweenNormals(FVector::UpVector, Axis);
	}

	TArray<FBFHitSweepStep> MakeSweepSteps(TFunctionRef<FTransform(float Position)> WeaponPoseAt, const FFloatInterval& Interval, const FBFWeaponSweepShape& Shape, float SubdivisionDistance, int32 MaxSubdivisions)
	{
		const FVector Center = GetShapeCenter(Shape);
		const float TipTravel = static_cast<float>(FVector::Dist(WeaponPoseAt(Interval.Min).TransformPosition(Shape.End), WeaponPoseAt(Interval.Max).TransformPosition(Shape.End)));
		const int32 Count = CountSweepSubdivisions(TipTravel, SubdivisionDistance, MaxSubdivisions);

		TArray<FBFHitSweepStep> Steps;
		Steps.Reserve(Count);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FBFHitSweepStep Step;
			Step.StartPosition = FMath::Lerp(Interval.Min, Interval.Max, static_cast<float>(Index) / Count);
			Step.EndPosition = FMath::Lerp(Interval.Min, Interval.Max, static_cast<float>(Index + 1) / Count);
			Step.Start = WeaponPoseAt(Step.StartPosition).TransformPosition(Center);
			Step.End = WeaponPoseAt(Step.EndPosition).TransformPosition(Center);
			Step.Rotation = GetCapsuleRotation(Shape, WeaponPoseAt((Step.StartPosition + Step.EndPosition) * 0.5f).GetRotation());
			Steps.Add(Step);
		}
		return Steps;
	}

	TArray<FHitResult> SelectNewHits(TConstArrayView<FHitResult> Hits, const TSet<TObjectKey<AActor>>& AlreadyHit, const AActor* Self)
	{
		TMap<TObjectKey<AActor>, FHitResult> Earliest;
		for (const FHitResult& Hit : Hits)
		{
			const AActor* Actor = Hit.GetActor();
			if (!Actor || Actor == Self || AlreadyHit.Contains(Actor))
			{
				continue;
			}
			const FHitResult* Existing = Earliest.Find(Actor);
			if (!Existing || Hit.Time < Existing->Time)
			{
				Earliest.Add(Actor, Hit);
			}
		}

		TArray<FHitResult> NewHits;
		Earliest.GenerateValueArray(NewHits);
		NewHits.StableSort([](const FHitResult& A, const FHitResult& B) { return A.Time < B.Time; });
		return NewHits;
	}
}
