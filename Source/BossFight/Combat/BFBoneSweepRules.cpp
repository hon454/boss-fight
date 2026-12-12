#include "Combat/BFBoneSweepRules.h"

#include "Combat/BFHitDetectionRules.h"

namespace BFBoneSweepRules
{
	FVector GetCenter(const FBFBoneSweepSegment& Segment)
	{
		return (Segment.Start + Segment.End) * 0.5;
	}

	float GetHalfHeight(const FBFBoneSweepSegment& Segment, float Radius)
	{
		return static_cast<float>(FVector::Dist(Segment.Start, Segment.End)) * 0.5f + Radius;
	}

	FQuat GetRotation(const FBFBoneSweepSegment& Segment)
	{
		const FVector Axis = (Segment.End - Segment.Start).GetSafeNormal();
		return Axis.IsNearlyZero() ? FQuat::Identity : FQuat::FindBetweenNormals(FVector::UpVector, Axis);
	}

	float GetMaxTravel(TConstArrayView<FBFBoneSweepSegment> From, TConstArrayView<FBFBoneSweepSegment> To)
	{
		float Travel = 0.f;
		for (int32 Index = 0; Index < FMath::Min(From.Num(), To.Num()); ++Index)
		{
			Travel = FMath::Max(Travel, static_cast<float>(FVector::Dist(From[Index].Start, To[Index].Start)));
			Travel = FMath::Max(Travel, static_cast<float>(FVector::Dist(From[Index].End, To[Index].End)));
		}
		return Travel;
	}

	TArray<FBFBoneSweepStep> MakeSweepSteps(TFunctionRef<TArray<FBFBoneSweepSegment>(float Position)> SegmentsAt, const FFloatInterval& Interval, TConstArrayView<float> Radii,
		float SubdivisionDistance, int32 MaxSubdivisions)
	{
		TArray<FBFBoneSweepStep> Steps;
		TArray<FBFBoneSweepSegment> Previous = SegmentsAt(Interval.Min);
		const TArray<FBFBoneSweepSegment> Last = SegmentsAt(Interval.Max);
		const int32 Count = BFHitDetectionRules::CountSweepSubdivisions(GetMaxTravel(Previous, Last), SubdivisionDistance, MaxSubdivisions);
		const int32 ShapeCount = FMath::Min(Previous.Num(), Radii.Num());
		float PreviousPosition = Interval.Min;
		for (int32 Step = 1; Step <= Count; ++Step)
		{
			const float Position = Step == Count ? Interval.Max : FMath::Lerp(Interval.Min, Interval.Max, static_cast<float>(Step) / Count);
			TArray<FBFBoneSweepSegment> Current = Step == Count ? Last : SegmentsAt(Position);
			for (int32 Shape = 0; Shape < FMath::Min(ShapeCount, Current.Num()); ++Shape)
			{
				FBFBoneSweepStep& Out = Steps.AddDefaulted_GetRef();
				Out.ShapeIndex = Shape;
				Out.Start = GetCenter(Previous[Shape]);
				Out.End = GetCenter(Current[Shape]);
				Out.Rotation = GetRotation(Current[Shape]);
				Out.Radius = Radii[Shape];
				Out.HalfHeight = FMath::Max(GetHalfHeight(Previous[Shape], Radii[Shape]), GetHalfHeight(Current[Shape], Radii[Shape]));
				Out.StartPosition = PreviousPosition;
				Out.EndPosition = Position;
			}
			Previous = MoveTemp(Current);
			PreviousPosition = Position;
		}
		return Steps;
	}

	TConstArrayView<FBFBoneSweepShape> SelectWindowShapes(TConstArrayView<FBFBoneSweepShape> DefaultShapes, TConstArrayView<FBFBoneSweepShapeList> WindowShapes, int32 WindowIndex)
	{
		if (WindowShapes.IsValidIndex(WindowIndex) && !WindowShapes[WindowIndex].Shapes.IsEmpty())
		{
			return WindowShapes[WindowIndex].Shapes;
		}
		return DefaultShapes;
	}
}
