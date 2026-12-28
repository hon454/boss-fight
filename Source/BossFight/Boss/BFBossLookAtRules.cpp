#include "Boss/BFBossLookAtRules.h"

#include "Boss/BFBossLookAtSettings.h"

namespace
{
	bool HasReached(const FBFBossLookAtMotion& Motion, const FBFBossLookAtGoal& Goal)
	{
		return Motion.ToWeight == Goal.Weight && Motion.ToNeck == Goal.Neck;
	}

	FBFBossLookAtMotion StartBlend(const FBFBossLookAtMotion& Current, const FBFBossLookAtGoal& Goal)
	{
		FBFBossLookAtMotion Started = Current;
		Started.FromWeight = Current.Weight;
		Started.ToWeight = Goal.Weight;
		// A head that shows nothing takes the new neck at once.
		Started.FromNeck = Current.Weight > 0.f ? Current.Neck : Goal.Neck;
		Started.FromNeck.Shares.SetNumZeroed(Goal.Neck.Shares.Num());
		Started.ToNeck = Goal.Neck;
		Started.Progress = 0.f;
		return Started;
	}

	FBFBossLookAtNeck Blend(const FBFBossLookAtNeck& From, const FBFBossLookAtNeck& To, float Alpha)
	{
		FBFBossLookAtNeck Blended;
		Blended.Sideways = FMath::Lerp(From.Sideways, To.Sideways, Alpha);
		Blended.LiftDegrees = FMath::Lerp(From.LiftDegrees, To.LiftDegrees, Alpha);
		Blended.Shares.SetNumUninitialized(To.Shares.Num());
		for (int32 Index = 0; Index < To.Shares.Num(); ++Index)
		{
			Blended.Shares[Index] = FMath::Lerp(From.Shares[Index], To.Shares[Index], Alpha);
		}
		return Blended;
	}

	// A goal without a maximum keeps the one the head had until its blend ends. A head that shows nothing has none to keep.
	float FindMaxTurn(const FBFBossLookAtMotion& Current, const FBFBossLookAtGoal& Goal)
	{
		return Goal.MaxTurnDegreesPerSecond > 0.f ? Goal.MaxTurnDegreesPerSecond : Current.Weight > 0.f ? Current.MaxTurnDegreesPerSecond : 0.f;
	}

	FBFBossLookAtMotion Move(const FBFBossLookAtMotion& From, const FBFBossLookAtGoal& Goal, float MaxTurn, float Seconds)
	{
		FBFBossLookAtMotion Moved = From;
		if (Goal.FollowEaseSeconds > 0.f && Goal.FollowDegreesPerSecond > 0.f)
		{
			Moved.Speed = BFBossLookAtRules::EaseSpeed(From.Speed, From.Angles, Goal.Angles, Goal.FollowDegreesPerSecond, Goal.FollowEaseSeconds, Seconds);
			Moved.Angles = { From.Angles.Yaw + Moved.Speed.Yaw * Seconds, From.Angles.Pitch + Moved.Speed.Pitch * Seconds };
		}
		else
		{
			Moved.Angles = BFBossLookAtRules::StepToward(From.Angles, Goal.Angles, Goal.FollowDegreesPerSecond, Seconds);
			const float PerSecond = Seconds > 0.f ? 1.f / Seconds : 0.f;
			Moved.Speed = { (Moved.Angles.Yaw - From.Angles.Yaw) * PerSecond, (Moved.Angles.Pitch - From.Angles.Pitch) * PerSecond };
		}
		Moved.GoalYaw = Goal.Angles.Yaw;
		// A blend without a length cannot run slower.
		const float BlendSeconds = MaxTurn > 0.f ? FMath::Max(Goal.BlendSeconds, UE_KINDA_SMALL_NUMBER) : Goal.BlendSeconds;
		Moved.Progress = BFBossLookAtRules::StepAlpha(From.Progress, 1.f, BlendSeconds, Seconds);
		const float Eased = BFBossLookAtRules::EaseAlpha(Moved.Progress);
		Moved.Weight = FMath::Lerp(From.FromWeight, From.ToWeight, Eased);
		Moved.Neck = Blend(From.FromNeck, From.ToNeck, Eased);
		Moved.MaxTurnDegreesPerSecond = Goal.MaxTurnDegreesPerSecond > 0.f || Moved.Progress < 1.f ? MaxTurn : 0.f;
		return Moved;
	}
}

namespace BFBossLookAtRules
{
	FBFBossLookAtChoice ChooseAim(const FBFBossLookAtOptions& Options)
	{
		FBFBossLookAtChoice Choice;
		Choice.Source = Options.bForced ? EBFBossLookAtSource::Forced : Options.bWindowOpen ? EBFBossLookAtSource::Window
			: Options.bWatching ? EBFBossLookAtSource::Watch : EBFBossLookAtSource::None;
		const EBFBossLookAtAim Aim = Choice.Source == EBFBossLookAtSource::Window ? Options.WindowAim : EBFBossLookAtAim::FollowTarget;
		if (Choice.Source == EBFBossLookAtSource::None || Aim == EBFBossLookAtAim::KeepAngles)
		{
			return Choice;
		}
		Choice.Point = Aim == EBFBossLookAtAim::KeepPoint ? Options.KeptPoint : Options.TargetPoint;
		if (Aim == EBFBossLookAtAim::FollowSideways)
		{
			Choice.Pitch = Options.KeptPitch;
		}
		return Choice.Point.IsSet() ? Choice : FBFBossLookAtChoice();
	}

	bool WatchesInAttack(bool bWatchAfterFollowThrough, TOptional<float> MontagePosition, float FollowThroughEnd)
	{
		return bWatchAfterFollowThrough && (!MontagePosition || *MontagePosition >= FollowThroughEnd);
	}

	FBFBossLookAtAngles ShownTurn(const FBFBossLookAtMotion& Motion)
	{
		return { Motion.Angles.Yaw * Motion.Weight, Motion.Angles.Pitch * Motion.Weight };
	}

	FBFBossLookAtMotion Advance(const FBFBossLookAtMotion& Current, const FBFBossLookAtGoal& Goal, float DeltaSeconds)
	{
		const FBFBossLookAtMotion Start = HasReached(Current, Goal) ? Current : StartBlend(Current, Goal);
		const FBFBossLookAtAngles Shown = ShownTurn(Current);
		const float MaxTurn = FindMaxTurn(Current, Goal);
		const auto IsTooFast = [&Shown, MaxTurn, DeltaSeconds](const FBFBossLookAtMotion& Next)
		{
			const FBFBossLookAtAngles Turn = ShownTurn(Next);
			return MaxTurn > 0.f && FVector2D(Turn.Yaw - Shown.Yaw, Turn.Pitch - Shown.Pitch).Size() > MaxTurn * DeltaSeconds;
		};
		FBFBossLookAtMotion Next = Move(Start, Goal, MaxTurn, DeltaSeconds);
		if (!IsTooFast(Next))
		{
			return Next;
		}
		constexpr int32 Halvings = 16;
		float Fits = 0.f;
		float TooLong = DeltaSeconds;
		for (int32 Halving = 0; Halving < Halvings; ++Halving)
		{
			const float Middle = 0.5f * (Fits + TooLong);
			(IsTooFast(Move(Start, Goal, MaxTurn, Middle)) ? TooLong : Fits) = Middle;
		}
		return Move(Start, Goal, MaxTurn, Fits);
	}

	FBFBossLookAtAngles AnglesToTarget(const FVector& PivotLocal, const FVector& TargetLocal)
	{
		const FVector Direction = TargetLocal - PivotLocal;
		if (Direction.IsNearlyZero())
		{
			return {};
		}
		const FRotator Rotation = Direction.Rotation();
		return { static_cast<float>(FRotator::NormalizeAxis(Rotation.Yaw)), static_cast<float>(FRotator::NormalizeAxis(Rotation.Pitch)) };
	}

	FVector AimDirection(const FVector& OriginLocal, const FVector& TargetLocal, const FBFBossLookAtNearest& Nearest)
	{
		const FVector Direction = TargetLocal - OriginLocal;
		const bool bFarAhead = Nearest.YawDistance <= 0.f || Direction.X >= Nearest.YawDistance;
		const bool bFarAway = TargetLocal.Size2D() >= Nearest.PitchDistance;
		if (bFarAhead && bFarAway)
		{
			return Direction;
		}
		const FVector Pushed = bFarAway ? TargetLocal : TargetLocal.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector) * Nearest.PitchDistance;
		const FVector Sideways = bFarAhead ? Direction : FVector(Nearest.YawDistance, Direction.Y, 0.0);
		const FVector Level = Sideways.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector) * FVector::Dist2D(OriginLocal, Pushed);
		return FVector(Level.X, Level.Y, Direction.Z);
	}

	bool IsBeyondYawLimit(const FBFBossLookAtAngles& ToTarget, const FBFBossLookAtLimits& Limits)
	{
		return FMath::Abs(ToTarget.Yaw) > Limits.YawLimitDegrees;
	}

	FBFBossLookAtAngles DesiredAngles(const FBFBossLookAtAngles& ToTarget, const FBFBossLookAtLimits& Limits)
	{
		if (IsBeyondYawLimit(ToTarget, Limits) && Limits.BeyondLimit == EBFBossLookAtBeyondLimit::ReturnForward)
		{
			return {};
		}
		return { FMath::Clamp(ToTarget.Yaw, -Limits.YawLimitDegrees, Limits.YawLimitDegrees),
			FMath::Clamp(ToTarget.Pitch, -Limits.PitchDownLimitDegrees, Limits.PitchUpLimitDegrees) };
	}

	FBFBossLookAtAngles WatchAngles(const FVector& PivotLocal, const FVector& TargetLocal, const FBFBossLookAtMotion& Motion,
		const FBFBossLookAtSteadyPoint& Steady, const FBFBossLookAtLimits& Limits)
	{
		const FVector FromSteady = TargetLocal - FVector(Steady.ForwardDistance, 0.0, 0.0);
		const float SteadyYaw = FromSteady.Rotation().Yaw;
		const bool bKeepsSide = SteadyYaw * Motion.GoalYaw < 0.f && FMath::Abs(SteadyYaw) > 180.f - Steady.SideSwitchDegrees;
		const float Side = bKeepsSide ? FMath::Sign(Motion.GoalYaw) : SteadyYaw < 0.f ? -1.f : 1.f;
		const auto OnSide = [Side, &Limits](FBFBossLookAtAngles ToTarget)
		{
			if (IsBeyondYawLimit(ToTarget, Limits) && ToTarget.Yaw * Side < 0.f)
			{
				ToTarget.Yaw += Side * 360.f;
			}
			return DesiredAngles(ToTarget, Limits);
		};
		const FBFBossLookAtAngles ToTarget = AnglesToTarget(PivotLocal, TargetLocal);
		const auto Share = [](float Close, float Far, double Distance) { return FMath::Clamp(FMath::GetRangePct(Close, Far, static_cast<float>(Distance)), 0.f, 1.f); };
		const float HeadShare = Share(Steady.CloseDistance, Steady.FarDistance, FromSteady.Size2D())
			* Share(Steady.HeadCloseDistance, Steady.HeadFarDistance, FVector::Dist2D(PivotLocal, TargetLocal));
		FBFBossLookAtAngles Watching = OnSide(ToTarget);
		Watching.Yaw = FMath::Lerp(OnSide({ SteadyYaw, ToTarget.Pitch }).Yaw, Watching.Yaw, HeadShare);
		return Watching;
	}

	FBFBossLookAtAngles StepToward(const FBFBossLookAtAngles& Current, const FBFBossLookAtAngles& Desired, float MaxDegreesPerSecond, float DeltaSeconds)
	{
		const FVector2D From(Current.Yaw, Current.Pitch);
		const FVector2D Delta = FVector2D(Desired.Yaw, Desired.Pitch) - From;
		const double MaxStep = FMath::Max(0.f, MaxDegreesPerSecond) * FMath::Max(0.f, DeltaSeconds);
		const double Length = Delta.Size();
		if (Length <= MaxStep || Length <= UE_KINDA_SMALL_NUMBER)
		{
			return Desired;
		}
		const FVector2D To = From + Delta * (MaxStep / Length);
		return { static_cast<float>(To.X), static_cast<float>(To.Y) };
	}

	FBFBossLookAtAngles EaseSpeed(const FBFBossLookAtAngles& Speed, const FBFBossLookAtAngles& Current, const FBFBossLookAtAngles& Desired,
		float MaxDegreesPerSecond, float EaseSeconds, float DeltaSeconds)
	{
		const double Seconds = FMath::Max(0.f, DeltaSeconds);
		const double MaxSpeed = FMath::Max(0.f, MaxDegreesPerSecond);
		const double Acceleration = MaxSpeed / FMath::Max(EaseSeconds, UE_KINDA_SMALL_NUMBER);
		const FVector2D From = FVector2D(Speed.Yaw, Speed.Pitch).GetClampedToMaxSize(MaxSpeed);
		const FVector2D Left(Desired.Yaw - Current.Yaw, Desired.Pitch - Current.Pitch);
		// This frame's step and the way to a stop after it, v * t + v * v / (2 * a), take all that is left.
		const double Stopping = Acceleration * (FMath::Sqrt(Seconds * Seconds + 2.0 * Left.Size() / FMath::Max(Acceleration, UE_DOUBLE_SMALL_NUMBER)) - Seconds);
		const FVector2D Wanted = Left.GetSafeNormal() * FMath::Min(Stopping, MaxSpeed);
		const FVector2D To = From + (Wanted - From).GetClampedToMaxSize(Acceleration * Seconds);
		return { static_cast<float>(To.X), static_cast<float>(To.Y) };
	}

	FVector AimPoint(const FVector& PivotLocal, const FBFBossLookAtAngles& Angles, float Distance)
	{
		return PivotLocal + FRotator(Angles.Pitch, Angles.Yaw, 0.f).Vector() * Distance;
	}

	float StepAlpha(float Current, float Target, float BlendSeconds, float DeltaSeconds)
	{
		if (BlendSeconds <= 0.f)
		{
			return Target;
		}
		return FMath::FInterpConstantTo(Current, Target, DeltaSeconds, 1.f / BlendSeconds);
	}

	float BlendSeconds(float Current, float Target, float BlendInSeconds, float BlendOutSeconds)
	{
		return Target < Current && BlendOutSeconds > 0.f ? BlendOutSeconds : BlendInSeconds;
	}

	float EaseAlpha(float Linear)
	{
		return FMath::SmoothStep(0.f, 1.f, Linear);
	}

	TArray<float> SequentialWeights(TConstArrayView<float> Shares)
	{
		TArray<float> Weights;
		Weights.SetNumZeroed(Shares.Num());
		float Remaining = 0.f;
		for (int32 Index = Shares.Num() - 1; Index >= 0; --Index)
		{
			Remaining += FMath::Max(0.f, Shares[Index]);
			Weights[Index] = Remaining > 0.f ? FMath::Max(0.f, Shares[Index]) / Remaining : 0.f;
		}
		return Weights;
	}

	FBFBossLookAtNeck WatchNeck(TConstArrayView<float> Shares, float ShownLiftDegrees, float Weight)
	{
		constexpr float MaxLiftDegrees = 90.f;
		return { TArray<float>(Shares), 1.f, FMath::Min(ShownLiftDegrees / FMath::Max(Weight, UE_KINDA_SMALL_NUMBER), MaxLiftDegrees) };
	}

	TArray<float> AimWeights(const FBFBossLookAtNeck& Neck)
	{
		TArray<float> Weights = SequentialWeights(Neck.Shares);
		for (int32 Index = 0; Index < Weights.Num() - 1; ++Index)
		{
			Weights[Index] *= 1.f - Neck.Sideways;
		}
		return Weights;
	}

	TArray<float> SidewaysTurns(const FBFBossLookAtNeck& Neck)
	{
		TArray<float> Turns;
		Turns.SetNumZeroed(Neck.Shares.Num());
		float Whole = 0.f;
		for (const float Share : Neck.Shares)
		{
			Whole += FMath::Max(0.f, Share);
		}
		for (int32 Index = 0; Index < Turns.Num() - 1 && Whole > 0.f; ++Index)
		{
			Turns[Index] = FMath::Max(0.f, Neck.Shares[Index]) / Whole * Neck.Sideways;
		}
		return Turns;
	}
}
