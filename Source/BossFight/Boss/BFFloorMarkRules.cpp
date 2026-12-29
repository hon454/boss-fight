#include "Boss/BFFloorMarkRules.h"

TOptional<FFloatInterval> BFFloorMarkRules::FindTouchedFloor(float Height, float PitchDownDegrees, float SpreadDegrees, float Reach)
{
	const auto FindDistance = [Height, Reach](float DownDegrees)
	{
		if (DownDegrees >= 90.f)
		{
			return 0.f;
		}
		return DownDegrees <= 0.f ? Reach : FMath::Min(Height / FMath::Tan(FMath::DegreesToRadians(DownDegrees)), Reach);
	};
	const FFloatInterval Touched(FindDistance(PitchDownDegrees + SpreadDegrees), FindDistance(PitchDownDegrees - SpreadDegrees));
	return Height > 0.f && Touched.Min < Reach ? TOptional<FFloatInterval>(Touched) : TOptional<FFloatInterval>();
}

TArray<float> BFFloorMarkRules::PlaceAlong(const FFloatInterval& Touched, float HalfLength, float Spacing)
{
	TArray<float> Places;
	const float Step = FMath::Max(Spacing, 1.f);
	float Place = Touched.Min + HalfLength;
	do
	{
		Places.Add(Place);
		Place += Step;
	}
	while (Place + HalfLength <= Touched.Max);
	return Places;
}

bool BFFloorMarkRules::LeavesSpot(double Height, double MaxHeight)
{
	return Height <= MaxHeight;
}

bool BFFloorMarkRules::IsPawOnFloor(double Rise, double LiftHeight)
{
	return Rise <= LiftHeight;
}

bool BFFloorMarkRules::HasSlideEnded(double Rise, double LiftHeight, double Moved, double StillSpeed, double Seconds)
{
	return !IsPawOnFloor(Rise, LiftHeight) || Moved < StillSpeed * Seconds;
}

TOptional<float> BFFloorMarkRules::FindSlideHalfLength(double Way, float MinWay, float MinHalfLength, float MaxHalfLength)
{
	return Way >= MinWay ? TOptional<float>(FMath::Clamp(0.5f * static_cast<float>(Way), MinHalfLength, FMath::Max(MaxHalfLength, MinHalfLength))) : TOptional<float>();
}

bool BFFloorMarkRules::IsFree(TConstArrayView<FVector2D> Taken, const FVector2D& Place, float Spacing)
{
	return !Taken.ContainsByPredicate([&Place, Spacing](const FVector2D& Other) { return FVector2D::DistSquared(Other, Place) < FMath::Square(Spacing); });
}
