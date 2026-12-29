#include "Boss/BFBossBodyPushOutRules.h"

#include "Algo/Find.h"
#include "Algo/MinElement.h"

namespace BFBossBodyPushOutRules
{
	static constexpr int32 BisectionSteps = 20;

	static void ClosestPoints(const FBFPushBody& Body, const FBFPushCapsule& Capsule, FVector& OnBody, FVector& OnCapsule)
	{
		const FVector Half(0.f, 0.f, Capsule.HalfSegment);
		FMath::SegmentDistToSegmentSafe(Body.Start, Body.End, Capsule.Center - Half, Capsule.Center + Half, OnBody, OnCapsule);
	}

	static float AxisDistance(const FBFPushBody& Body, const FBFPushCapsule& Capsule)
	{
		FVector OnBody, OnCapsule;
		ClosestPoints(Body, Capsule, OnBody, OnCapsule);
		return FVector::Dist(OnBody, OnCapsule);
	}

	// Distance along Direction at which the capsule is Needed away from the body's axis. The capsule starts closer than that.
	static float DistanceToLeave(const FBFPushBody& Body, const FBFPushCapsule& Capsule, const FVector& Direction, float Needed)
	{
		const auto DistanceAfter = [&Body, &Capsule, &Direction](float Move)
		{
			FBFPushCapsule Moved = Capsule;
			Moved.Center += Direction * Move;
			return AxisDistance(Body, Moved);
		};
		float Inside = 0.f;
		float Outside = Needed;
		while (DistanceAfter(Outside) < Needed)
		{
			Inside = Outside;
			Outside *= 2.f;
		}
		for (int32 Step = 0; Step < BisectionSteps; ++Step)
		{
			const float Middle = (Inside + Outside) * 0.5f;
			(DistanceAfter(Middle) < Needed ? Inside : Outside) = Middle;
		}
		return Outside;
	}

	static const FBFPushBody* FindDeepest(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule)
	{
		const FBFPushBody* Deepest = nullptr;
		float Depth = 0.f;
		for (const FBFPushBody& Body : Bodies)
		{
			const float BodyDepth = PenetrationDepth(Body, Capsule);
			if (BodyDepth > Depth)
			{
				Depth = BodyDepth;
				Deepest = &Body;
			}
		}
		return Deepest;
	}

	static float DistanceToLeaveAll(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, const FVector& Direction, float Separation, int32 MaxIterations)
	{
		FBFPushCapsule Moved = Capsule;
		float Distance = 0.f;
		for (int32 Iteration = 0; Iteration < MaxIterations; ++Iteration)
		{
			const FBFPushBody* Deepest = FindDeepest(Bodies, Moved);
			if (!Deepest)
			{
				return Distance;
			}
			const float Step = DistanceToLeave(*Deepest, Moved, Direction, Deepest->Radius + Moved.Radius + Separation);
			Distance += Step;
			Moved.Center += Direction * Step;
		}
		return FindDeepest(Bodies, Moved) ? UE_MAX_FLT : Distance;
	}

	// Distance along Side that leaves the whole path of the body, not only the body where it is now.
	static float DistanceToLeavePath(const FBFPushBody& Body, const FBFPushCapsule& Capsule, const FVector& Motion, const FVector& Side, float Separation)
	{
		FBFPushBody Path = Body;
		for (FVector* Point : { &Path.Start, &Path.End })
		{
			*Point += Motion * FVector::DotProduct(Capsule.Center - *Point, Motion);
		}
		const float Needed = Body.Radius + Capsule.Radius + Separation;
		return AxisDistance(Path, Capsule) < Needed ? DistanceToLeave(Path, Capsule, Side, Needed) : 0.f;
	}

	static FVector HorizontalMotionAtContact(const FBFPushBody& Body, const FBFPushCapsule& Capsule)
	{
		FVector OnBody, OnCapsule;
		ClosestPoints(Body, Capsule, OnBody, OnCapsule);
		const FVector Axis = Body.End - Body.Start;
		const float Along = Axis.IsNearlyZero() ? 0.f : FMath::Clamp(FVector::DotProduct(OnBody - Body.Start, Axis) / Axis.SizeSquared(), 0.f, 1.f);
		const FVector Motion = FMath::Lerp(Body.StartMotion, Body.EndMotion, Along);
		return FVector(Motion.X, Motion.Y, 0.f);
	}

	static const FBFPushBody* FindFastestOverlapping(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, FVector& OutMotion)
	{
		const FBFPushBody* Fastest = nullptr;
		OutMotion = FVector::ZeroVector;
		for (const FBFPushBody& Body : Bodies)
		{
			if (PenetrationDepth(Body, Capsule) > 0.f)
			{
				const FVector BodyMotion = HorizontalMotionAtContact(Body, Capsule);
				if (BodyMotion.SizeSquared() > OutMotion.SizeSquared())
				{
					OutMotion = BodyMotion;
					Fastest = &Body;
				}
			}
		}
		return Fastest;
	}

	float PenetrationDepth(const FBFPushBody& Body, const FBFPushCapsule& Capsule)
	{
		return FMath::Max(Body.Radius + Capsule.Radius - AxisDistance(Body, Capsule), 0.f);
	}

	const FBFPushBody* FindPushingBody(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, float MinMotion)
	{
		FVector Motion;
		const FBFPushBody* Fastest = FindFastestOverlapping(Bodies, Capsule, Motion);
		return Fastest && Motion.Size() >= FMath::Max(MinMotion, UE_KINDA_SMALL_NUMBER) ? Fastest : FindDeepest(Bodies, Capsule);
	}

	bool KeepsNoPushWindow(const FBFNoPushWindow& Window, TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, int32 HitWindowSerial)
	{
		return !Window.ClosedAtHitWindow.IsSet() || (*Window.ClosedAtHitWindow == HitWindowSerial && Bodies.ContainsByPredicate([&Window, &Capsule](const FBFPushBody& Body)
			{ return Window.Bones.Contains(Body.BoneName) && PenetrationDepth(Body, Capsule) > 0.f; }));
	}

	bool IsInNoPushWindow(const FBFPushBody& Body, TConstArrayView<FBFNoPushWindow> Windows)
	{
		return Windows.ContainsByPredicate([&Body](const FBFNoPushWindow& Window) { return Window.Bones.Contains(Body.BoneName); });
	}

	FVector TakeBackWalkInto(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, const FVector& Walked)
	{
		const FVector Level(Walked.X, Walked.Y, 0.f);
		TArray<FVector> Outs;
		for (const FBFPushBody& Body : Bodies)
		{
			const FVector Out = HorizontalPush(Body, Capsule, 0.f).GetSafeNormal();
			if (!Out.IsZero())
			{
				Outs.Add(Out);
			}
		}
		const auto GoesIntoABody = [&Outs](const FVector& Step)
		{
			return Outs.ContainsByPredicate([&Step](const FVector& Out) { return FVector::DotProduct(Step, Out) < -UE_KINDA_SMALL_NUMBER; });
		};
		if (!GoesIntoABody(Level))
		{
			return FVector::ZeroVector;
		}

		// Sliding along one body may lead into the next one, as between two toes. When it always does, he keeps nothing.
		FVector Kept = FVector::ZeroVector;
		for (const FVector& Out : Outs)
		{
			const FVector Along = Level - Out * FMath::Min(FVector::DotProduct(Level, Out), 0.f);
			if (!GoesIntoABody(Along) && Along.SizeSquared() > Kept.SizeSquared())
			{
				Kept = Along;
			}
		}
		return Kept - Level;
	}

	FVector HorizontalPush(const FBFPushBody& Body, const FBFPushCapsule& Capsule, float Separation)
	{
		const float Needed = Body.Radius + Capsule.Radius + Separation;
		FVector OnBody, OnCapsule;
		ClosestPoints(Body, Capsule, OnBody, OnCapsule);
		if (FVector::Dist(OnBody, OnCapsule) >= Needed)
		{
			return FVector::ZeroVector;
		}

		FVector Direction = (OnCapsule - OnBody).GetSafeNormal2D();
		if (Direction.IsNearlyZero())
		{
			// The two axes cross, so the nearest point gives no side. Leave across the body.
			const FVector Axis = (Body.End - Body.Start).GetSafeNormal2D();
			Direction = Axis.IsNearlyZero() ? FVector::ForwardVector : FVector(-Axis.Y, Axis.X, 0.f);
		}

		return Direction * DistanceToLeave(Body, Capsule, Direction, Needed);
	}

	FVector ResolvePush(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, float Separation, int32 MaxIterations)
	{
		FBFPushCapsule Moved = Capsule;
		for (int32 Iteration = 0; Iteration < MaxIterations; ++Iteration)
		{
			const FBFPushBody* Deepest = FindDeepest(Bodies, Moved);
			if (!Deepest)
			{
				break;
			}
			Moved.Center += HorizontalPush(*Deepest, Moved, Separation);
		}
		return Moved.Center - Capsule.Center;
	}

	FVector ResolvePushAroundMotion(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, const FBFPushAroundParams& Params, EBFPushExit& HeldExit)
	{
		FVector Motion;
		const FBFPushBody* Striking = FindFastestOverlapping(Bodies, Capsule, Motion);
		if (!Striking || Motion.Size() < FMath::Max(Params.MinMotion, UE_KINDA_SMALL_NUMBER))
		{
			return ResolvePush(Bodies, Capsule, Params.Separation, Params.MaxIterations);
		}

		struct FWay
		{
			EBFPushExit Exit;
			FVector Direction;
			float Distance;
			float WholeDistance;
		};
		const FVector Ahead = Motion.GetUnsafeNormal();
		const FVector Right(-Ahead.Y, Ahead.X, 0.f);
		FWay Ways[] = { { EBFPushExit::Left, -Right }, { EBFPushExit::Right, Right }, { EBFPushExit::Behind, -Ahead } };
		for (FWay& Way : Ways)
		{
			Way.Distance = DistanceToLeaveAll(Bodies, Capsule, Way.Direction, Params.Separation, Params.MaxIterations);
			Way.WholeDistance = Way.Exit == EBFPushExit::Behind ? Way.Distance : FMath::Max(Way.Distance, DistanceToLeavePath(*Striking, Capsule, Ahead, Way.Direction, Params.Separation));
		}

		const FWay* Shortest = Algo::MinElementBy(Ways, &FWay::WholeDistance);
		const FWay* Held = Algo::FindBy(Ways, HeldExit, &FWay::Exit);
		const FWay& Behind = Ways[2];
		const FWay* Chosen = !Held ? Shortest : Behind.WholeDistance < Held->WholeDistance ? &Behind : Held;
		if (Chosen->Distance > Params.MaxDetour)
		{
			Chosen = Shortest;
		}
		if (Chosen->Distance > Params.MaxDetour)
		{
			return ResolvePush(Bodies, Capsule, Params.Separation, Params.MaxIterations);
		}
		HeldExit = Chosen->Exit;
		return Chosen->Direction * Chosen->Distance;
	}

	FVector KeepPushFromTurningBack(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, const FBFPushAroundParams& Params, const FVector& Push, FVector& HeldDirection)
	{
		if (Push.IsNearlyZero())
		{
			return Push;
		}
		FVector Kept = Push;
		if (FVector::DotProduct(Push, HeldDirection) < 0.f)
		{
			FVector Motion;
			FindFastestOverlapping(Bodies, Capsule, Motion);
			const FVector Ahead = Motion.GetSafeNormal();
			const FVector Side(-Ahead.Y, Ahead.X, 0.f);
			const FVector Clear = (HeldDirection - Ahead * FMath::Max(FVector::DotProduct(HeldDirection, Ahead), 0.f)).GetSafeNormal();
			const TArray<FVector, TInlineAllocator<2>> Directions = Clear.IsZero() ? TArray<FVector, TInlineAllocator<2>>{ Side, -Side } : TArray<FVector, TInlineAllocator<2>>{ Clear };
			float Shortest = Params.MaxDetour;
			for (const FVector& Direction : Directions)
			{
				const float Distance = DistanceToLeaveAll(Bodies, Capsule, Direction, Params.Separation, Params.MaxIterations);
				if (Distance <= Shortest)
				{
					Shortest = Distance;
					Kept = Direction * Distance;
				}
			}
		}
		HeldDirection = Kept.GetSafeNormal();
		return Kept;
	}

	FVector LimitPush(const FVector& Push, float MaxSpeed, float DeltaSeconds)
	{
		return MaxSpeed > 0.f ? Push.GetClampedToMaxSize(MaxSpeed * DeltaSeconds) : Push;
	}
}
