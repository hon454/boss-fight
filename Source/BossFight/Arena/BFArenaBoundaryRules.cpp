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

	float GetRoom(const FVector& Center, float Radius, float Margin, const FVector& Start, const FVector& Direction)
	{
		const double Inside = Radius - Margin;
		const FVector2D Along(Direction.GetSafeNormal2D());
		if (Inside <= 0.0 || Along.IsZero())
		{
			return 0.f;
		}
		const FVector2D FromCenter(Start - Center);
		const double ToMiddle = -FVector2D::DotProduct(FromCenter, Along);
		const double HalfChordSquared = FMath::Square(Inside) - (FromCenter.SizeSquared() - FMath::Square(ToMiddle));
		return HalfChordSquared < 0.0 ? 0.f : static_cast<float>(FMath::Max(ToMiddle + FMath::Sqrt(HalfChordSquared), 0.0));
	}

	float GetSideDistance(const FVector& Start, const FVector& Direction, float Length, const FVector& Point)
	{
		const FVector2D From(Start);
		const FVector2D To = From + FVector2D(Direction.GetSafeNormal2D()) * Length;
		return static_cast<float>(FVector2D::Distance(FMath::ClosestPointOnSegment2D(FVector2D(Point), From, To), FVector2D(Point)));
	}

	FVector FindWalkDirection(const FVector& Center, float Radius, float Margin, const FBFWalkQuery& Query)
	{
		constexpr float AngleStep = 1.f;
		// Ways this much alike count as equal. The one closest to straight ahead wins.
		constexpr float Tolerance = 1.f;

		const FVector Ahead = Query.Facing.GetSafeNormal2D();
		const auto ForEachWay = [&](float MaxAngle, TFunctionRef<void(const FVector&, float, float)> Visit)
		{
			for (float Angle = 0.f; Angle <= MaxAngle; Angle += AngleStep)
			{
				for (const float Side : { 1.f, -1.f })
				{
					const FVector Way = Ahead.RotateAngleAxis(Side * Angle, FVector::UpVector);
					const float Room = GetRoom(Center, Radius, Margin, Query.Start, Way);
					if (Room >= Query.Distance)
					{
						Visit(Way, Room, GetSideDistance(Query.Start, Way, Query.Distance + Query.HeadReach, Query.Target));
					}
				}
			}
		};
		const auto FindWidest = [&](float MaxAngle, float MinSide)
		{
			TOptional<FVector> Widest;
			float MostRoom = 0.f;
			ForEachWay(MaxAngle, [&](const FVector& Way, float Room, float Side)
			{
				if (Side >= MinSide && (!Widest || Room > MostRoom + Tolerance))
				{
					Widest = Way;
					MostRoom = Room;
				}
			});
			return Widest;
		};

		const FVector ToCenter = (Center - Query.Start).GetSafeNormal2D();
		const FVector Fallback = ToCenter.IsZero() ? Ahead : ToCenter;
		if (!FindWidest(Query.MaxAngle, 0.f))
		{
			return Fallback;
		}
		for (const float MaxAngle : { Query.MaxAngle, Query.WideMaxAngle })
		{
			if (const TOptional<FVector> Way = FindWidest(MaxAngle, Query.SideDistance))
			{
				return *Way;
			}
		}
		float FarthestSide = 0.f;
		ForEachWay(Query.WideMaxAngle, [&FarthestSide](const FVector&, float, float Side) { FarthestSide = FMath::Max(FarthestSide, Side); });
		return FindWidest(Query.WideMaxAngle, FarthestSide - Tolerance).Get(Fallback);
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
