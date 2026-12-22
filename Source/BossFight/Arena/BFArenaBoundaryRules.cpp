#include "Arena/BFArenaBoundaryRules.h"

#include "Math/RotationMatrix.h"

namespace BFArenaBoundaryRules
{
	namespace
	{
		constexpr float UnitMeshSize = 100.f;
		constexpr int32 MinSegments = 3;

		float HalfSegmentAngle(int32 Segments)
		{
			return UE_PI / Segments;
		}

		FVector SegmentDirection(int32 Index, int32 Segments)
		{
			const float Angle = UE_TWO_PI * Index / Segments;
			return FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		}
	}

	bool CanReach(const FVector& Center, float Radius, float BodyMargin, const FVector& Start, const FVector& Direction, float Distance)
	{
		const float Room = Radius - BodyMargin;
		const FVector HorizontalDirection = Direction.GetSafeNormal2D();
		if (Room <= 0.f || Distance < 0.f || HorizontalDirection.IsZero())
		{
			return false;
		}
		const FVector Arrival = Start + HorizontalDirection * Distance;
		return FVector::DistSquared2D(Arrival, Center) <= FMath::Square(Room);
	}

	float GetRingInnerDistance(float Radius, int32 Segments)
	{
		return Segments >= MinSegments ? Radius * FMath::Cos(HalfSegmentAngle(Segments)) : 0.f;
	}

	TArray<FTransform> MakeRingBlocks(float Radius, float Height, float Thickness, int32 Segments)
	{
		TArray<FTransform> Blocks;
		if (Radius <= 0.f || Height <= 0.f || Thickness <= 0.f || Segments < MinSegments)
		{
			return Blocks;
		}
		const float InnerDistance = GetRingInnerDistance(Radius, Segments);
		const float OuterWidth = 2.f * (InnerDistance + Thickness) * FMath::Tan(HalfSegmentAngle(Segments));
		const FVector Scale = FVector(Thickness, OuterWidth, Height) / UnitMeshSize;
		Blocks.Reserve(Segments);
		for (int32 Index = 0; Index < Segments; ++Index)
		{
			const FVector Outward = SegmentDirection(Index, Segments);
			const FVector Middle = Outward * (InnerDistance + Thickness * 0.5f) + FVector::UpVector * (Height * 0.5f);
			Blocks.Emplace(FRotationMatrix::MakeFromXZ(Outward, FVector::UpVector).ToQuat(), Middle, Scale);
		}
		return Blocks;
	}
}
