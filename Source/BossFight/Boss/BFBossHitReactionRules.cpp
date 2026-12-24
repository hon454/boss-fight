#include "Boss/BFBossHitReactionRules.h"

namespace BFBossHitReactionRules
{
	namespace
	{
		constexpr double MaxDampingRatio = 0.99;
		// Moving the body toward one foot can take it away from another. Every pass also applies the limits below again, so more passes
		// hold the body tighter: a leg alone ends at 0.35 radians and 0.49 of its bend after one pass, at 0.21 and 0.30 after eight.
		constexpr int32 ReachPasses = 8;
		// How far one pass lets a flinch fold a leg, in radians of its joint, and the share of its bend in the clip that it lets open.
		constexpr double MaxFold = 0.35;
		constexpr double MaxOpenShare = 0.5;
		// A flinch bends a leg freely up to this share of the limit.
		constexpr double FreeShare = 0.5;
		// The share of the bend that stays on the side the joint bends to.
		constexpr double MinBendShare = 0.5;
		// Montage positions are floats, and the engine stops a hair before the end of a section.
		constexpr double PositionTolerance = 1.e-3;

		double SoftLimit(double Value, double Limit)
		{
			const double Free = Limit * FreeShare;
			const double Rest = Limit - Free;
			return Value <= Free ? Value : Free + (Rest > 0.0 ? Rest * (1.0 - FMath::Exp((Free - Value) / Rest)) : 0.0);
		}

		// The angle of the joint, 0 for a straight leg, when the foot is this far from the hip.
		double BendAt(const FBFLegReach& Leg, double Distance)
		{
			const double Cos = (Distance * Distance - Leg.Upper * Leg.Upper - Leg.Lower * Leg.Lower) / (2.0 * Leg.Upper * Leg.Lower);
			return FMath::Acos(FMath::Clamp(Cos, -1.0, 1.0));
		}

		double DistanceAt(const FBFLegReach& Leg, double Bend)
		{
			return FMath::Sqrt(FMath::Max(0.0, Leg.Upper * Leg.Upper + Leg.Lower * Leg.Lower + 2.0 * Leg.Upper * Leg.Lower * FMath::Cos(Bend)));
		}

		bool Jumped(double PreviousPosition, double Moved, double Position)
		{
			return !FMath::IsNearlyEqual(PreviousPosition + Moved, Position, PositionTolerance);
		}
	}

	double KickSpeed(double Distance, double FrequencyHz, double DampingRatio)
	{
		const double Damping = FMath::Clamp(DampingRatio, 0.0, MaxDampingRatio);
		const double Omega = UE_DOUBLE_TWO_PI * FrequencyHz;
		return Distance * Omega * FMath::Exp(Damping / FMath::Sqrt(1.0 - Damping * Damping) * FMath::Acos(Damping));
	}

	void StepSpring(FBFFlinchSpring& Spring, double DeltaSeconds, double FrequencyHz, double DampingRatio)
	{
		const double Damping = FMath::Clamp(DampingRatio, 0.0, MaxDampingRatio);
		const double Omega = UE_DOUBLE_TWO_PI * FrequencyHz;
		const double Damped = Omega * FMath::Sqrt(1.0 - Damping * Damping);
		if (Damped <= 0.0)
		{
			return;
		}
		const double Decay = FMath::Exp(-Damping * Omega * DeltaSeconds);
		const double Cos = FMath::Cos(Damped * DeltaSeconds);
		const double Sin = FMath::Sin(Damped * DeltaSeconds);
		const FVector Position = Spring.Position;
		const FVector Velocity = Spring.Velocity;
		Spring.Position = Decay * (Position * Cos + (Velocity + Position * (Damping * Omega)) * (Sin / Damped));
		Spring.Velocity = Decay * (Velocity * Cos - (Velocity * (Damping * Omega) + Position * (Omega * Omega)) * (Sin / Damped));
	}

	FVector PushDirection(const FVector& AttackerLocation, const FVector& ImpactPoint, const FVector& ImpactNormal, double UpwardBias)
	{
		FVector Direction = (ImpactPoint - AttackerLocation).GetSafeNormal2D();
		if (Direction.IsNearlyZero())
		{
			Direction = -ImpactNormal.GetSafeNormal2D();
		}
		return (Direction + FVector::UpVector * UpwardBias).GetSafeNormal();
	}

	FQuat PushRotation(const FVector& Pivot, const FVector& End, const FVector& Push, double FullDistance, double MaxAngleRadians)
	{
		const FVector Arm = End - Pivot;
		const FVector Axis = Arm ^ Push;
		const double ArmSquared = Arm.SizeSquared();
		if (ArmSquared <= UE_DOUBLE_SMALL_NUMBER || Axis.IsNearlyZero())
		{
			return FQuat::Identity;
		}
		const double Angle = Axis.Size() / ArmSquared;
		const double FullAngle = Angle * FullDistance / Push.Size();
		return FQuat(Axis.GetSafeNormal(), FullAngle > MaxAngleRadians ? Angle * MaxAngleRadians / FullAngle : Angle);
	}

	double StackScale(double SummedDistance, double MaxDistance)
	{
		return SummedDistance > MaxDistance ? MaxDistance / SummedDistance : 1.0;
	}

	FVector ReachCorrection(TConstArrayView<FBFLegReach> Legs, double MaxDistance)
	{
		FVector Correction = FVector::ZeroVector;
		for (int32 Pass = 0; Pass < ReachPasses; ++Pass)
		{
			for (const FBFLegReach& Leg : Legs)
			{
				const FVector ToFoot = Leg.Foot - (Leg.Hip + Correction);
				const double Distance = ToFoot.Size();
				if (Distance <= UE_DOUBLE_KINDA_SMALL_NUMBER || Leg.Upper * Leg.Lower <= UE_DOUBLE_KINDA_SMALL_NUMBER)
				{
					continue;
				}
				const double ClipBend = BendAt(Leg, Leg.ClipDistance);
				const double Added = BendAt(Leg, Distance) - ClipBend;
				const double Bend = ClipBend + (Added > 0.0 ? SoftLimit(Added, MaxFold) : -SoftLimit(-Added, ClipBend * MaxOpenShare));
				Correction += ToFoot * ((Distance - DistanceAt(Leg, Bend)) / Distance);
			}
		}
		return Correction.GetClampedToMaxSize(MaxDistance);
	}

	FVector KneeAim(const FBFLegPose& Clip, const FBFLegPose& Flinched, const FVector& ClipSide)
	{
		const FVector ClipLine = (Clip.Foot - Clip.Hip).GetSafeNormal();
		const FVector ClipKnee = FVector::VectorPlaneProject(Clip.Knee - Clip.Hip, ClipLine);
		const FVector Side = FVector::VectorPlaneProject(ClipSide, ClipLine).GetSafeNormal();
		const FVector Line = Flinched.Foot - Flinched.Hip;
		const double Length = Line.Size();
		if (Side.IsNearlyZero() || Length <= UE_DOUBLE_KINDA_SMALL_NUMBER)
		{
			return Flinched.Knee;
		}

		const double Upper = FVector::Dist(Clip.Hip, Clip.Knee);
		const double Lower = FVector::Dist(Clip.Knee, Clip.Foot);
		const double Along = (Length * Length + Upper * Upper - Lower * Lower) / (2.0 * Length);
		const double Bend = FMath::Sqrt(FMath::Max(0.0, Upper * Upper - Along * Along));
		const double ClipBend = ClipKnee.Size();
		// Without a flinch this is no more than the clip has, so the knee stays where the clip puts it.
		const double Least = FMath::Min(ClipKnee | Side, ClipBend * MinBendShare) + (Bend - ClipBend) * MinBendShare;

		const FVector FlinchedSide = FQuat::FindBetweenNormals(ClipLine, Line / Length).RotateVector(Side);
		return Flinched.Knee + FlinchedSide * FMath::Max(0.0, Least - ((Flinched.Knee - Flinched.Hip) | FlinchedSide));
	}

	double StretchStart(double PreviousPosition, double Moved, double Position, double SectionStart)
	{
		return Jumped(PreviousPosition, Moved, Position) ? FMath::Clamp(Position - Moved, FMath::Min(SectionStart, Position), Position) : PreviousPosition;
	}

	TOptional<FFloatInterval> StretchBeforeJump(double PreviousPosition, double Moved, double Position, double PreviousSectionEnd)
	{
		// The end itself belongs to the section that follows it, which the jump skips.
		const double End = FMath::Min(PreviousPosition + Moved, PreviousSectionEnd) - PositionTolerance;
		if (End <= PreviousPosition || !Jumped(PreviousPosition, Moved, Position))
		{
			return {};
		}
		return FFloatInterval(PreviousPosition, End);
	}

	double WindowWeight(double StretchStart, double Position, double NextMove, const FFloatInterval& Window, double FadeLength)
	{
		const double Left = Window.Min - NextMove - Position;
		if (Left <= 0.0)
		{
			return StretchStart <= Window.Max ? 0.0 : 1.0;
		}
		return FadeLength > 0.0 ? FMath::SmoothStep(0.0, 1.0, Left / FadeLength) : 1.0;
	}

	double StepWeight(double Current, double Target, double DeltaSeconds, double FadeSeconds)
	{
		return FadeSeconds > 0.0 ? FMath::Min(Target, Current + DeltaSeconds / FadeSeconds) : Target;
	}
}
