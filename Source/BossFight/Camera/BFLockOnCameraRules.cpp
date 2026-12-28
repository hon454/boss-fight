#include "Camera/BFLockOnCameraRules.h"

namespace BFLockOnCameraRules
{

namespace
{
	constexpr double MinViewDepth = 1.0;
	constexpr double PitchScanStepDegrees = 1.0;
	constexpr int32 PitchBisectSteps = 24;

	// Narrows [Low, High] to where A + B * T >= 0.
	bool ClipLinear(double A, double B, double& Low, double& High)
	{
		if (FMath::IsNearlyZero(B, 1e-12))
		{
			return A >= 0.0;
		}
		const double Root = -A / B;
		if (B > 0.0)
		{
			Low = FMath::Max(Low, Root);
		}
		else
		{
			High = FMath::Min(High, Root);
		}
		return Low <= High;
	}

	double FractionAt(const FBFLockOnPitchQuery& Query, double Pitch)
	{
		return GetVisibleFraction(Query.CameraLocation, FRotator(Pitch, Query.Yaw, 0.0), Query.VerticalHalfTan, Query.CapsuleBottom, Query.CapsuleTop);
	}
}

double GetVisibleFraction(const FVector& CameraLocation, const FRotator& Rotation, double VerticalHalfTan, const FVector& Bottom, const FVector& Top)
{
	const FRotationMatrix Matrix(Rotation);
	const FVector Forward = Matrix.GetUnitAxis(EAxis::X);
	const FVector Up = Matrix.GetUnitAxis(EAxis::Z);
	const FVector Start = Bottom - CameraLocation;
	const FVector Along = Top - Bottom;

	const double DepthStart = FVector::DotProduct(Start, Forward);
	const double DepthAlong = FVector::DotProduct(Along, Forward);
	const double HeightStart = FVector::DotProduct(Start, Up);
	const double HeightAlong = FVector::DotProduct(Along, Up);

	double Low = 0.0;
	double High = 1.0;
	if (!ClipLinear(DepthStart - MinViewDepth, DepthAlong, Low, High))
	{
		return 0.0;
	}
	const double ScreenLow = (HeightStart + Low * HeightAlong) / (DepthStart + Low * DepthAlong);
	const double ScreenHigh = (HeightStart + High * HeightAlong) / (DepthStart + High * DepthAlong);
	const double Span = FMath::Abs(ScreenHigh - ScreenLow);
	const double Visible = FMath::Max(0.0, FMath::Min(FMath::Max(ScreenLow, ScreenHigh), VerticalHalfTan) - FMath::Max(FMath::Min(ScreenLow, ScreenHigh), -VerticalHalfTan));
	const double InFront = High - Low;
	if (Span <= UE_DOUBLE_KINDA_SMALL_NUMBER)
	{
		return FMath::Abs(ScreenLow) <= VerticalHalfTan ? InFront : 0.0;
	}
	return InFront * Visible / Span;
}

double GetPlayerCheckYaw(const FVector& CameraLocation, double ViewYaw, double HorizontalHalfTan, const FVector& Player)
{
	const FVector2D ToPlayer(Player - CameraLocation);
	if (HorizontalHalfTan <= 0.0 || ToPlayer.IsNearlyZero())
	{
		return ViewYaw;
	}
	const double PlayerYaw = FMath::RadiansToDegrees(FMath::Atan2(ToPlayer.Y, ToPlayer.X));
	const double HalfView = FMath::RadiansToDegrees(FMath::Atan(HorizontalHalfTan));
	const double Off = FMath::FindDeltaAngleDegrees(ViewYaw, PlayerYaw);
	return FRotator::NormalizeAxis(PlayerYaw - FMath::Clamp(Off, -HalfView, HalfView));
}

double SolvePitch(const FBFLockOnPitchQuery& View)
{
	FBFLockOnPitchQuery Query = View;
	Query.Yaw = GetPlayerCheckYaw(View.CameraLocation, View.Yaw, View.HorizontalHalfTan, 0.5 * (View.CapsuleBottom + View.CapsuleTop));
	const double Followed = Query.ControlPitch + Query.FollowFraction * (Query.FramedPitch - Query.ControlPitch);
	const double Limited = FMath::Clamp(Followed, Query.MinPitch, Query.MaxPitch);
	if (Query.MinPlayerVisibleFraction <= 0.0 || FractionAt(Query, Limited) >= Query.MinPlayerVisibleFraction)
	{
		return Limited;
	}

	double Failing = Limited;
	double BestPitch = Limited;
	double BestFraction = FractionAt(Query, Limited);
	while (Failing > Query.MinPitch)
	{
		const double Candidate = FMath::Max(Failing - PitchScanStepDegrees, Query.MinPitch);
		const double Fraction = FractionAt(Query, Candidate);
		if (Fraction >= Query.MinPlayerVisibleFraction)
		{
			double Passing = Candidate;
			for (int32 Step = 0; Step < PitchBisectSteps; ++Step)
			{
				const double Middle = 0.5 * (Passing + Failing);
				if (FractionAt(Query, Middle) >= Query.MinPlayerVisibleFraction)
				{
					Passing = Middle;
				}
				else
				{
					Failing = Middle;
				}
			}
			return Passing;
		}
		if (Fraction > BestFraction)
		{
			BestFraction = Fraction;
			BestPitch = Candidate;
		}
		Failing = Candidate;
	}
	return BestPitch;
}

FRotator GetRotationWithoutPoint(const TOptional<FRotator>& Held, const FBFLockOnPitchQuery& Framed)
{
	return Held.IsSet() ? Held.GetValue() : FRotator(SolvePitch(Framed), Framed.Yaw, 0.0);
}

FVector LowerCamera(const FVector& PlayerCentre, const FVector& CameraLocation, double MaxElevationDegrees, double Alpha)
{
	const FVector Offset = CameraLocation - PlayerCentre;
	FRotator Direction = Offset.Rotation();
	if (Direction.Pitch <= MaxElevationDegrees)
	{
		return CameraLocation;
	}
	Direction.Pitch = FMath::Lerp(Direction.Pitch, MaxElevationDegrees, Alpha);
	return PlayerCentre + Direction.Vector() * Offset.Size();
}

double GetRaisedAlpha(double PointHeight, double StartHeight, double FullHeight)
{
	return FullHeight > StartHeight ? FMath::SmoothStep(StartHeight, FullHeight, PointHeight) : 0.0;
}

double StepRaisedAlpha(double HeldAlpha, double WantedAlpha, double DampingFactor, double DeltaSeconds)
{
	return DampingFactor > 0.0 ? FMath::Lerp(HeldAlpha, WantedAlpha, 1.0 - FMath::Exp(-DampingFactor * DeltaSeconds)) : WantedAlpha;
}

TOptional<double> GetScreenX(const FVector& CameraLocation, const FRotator& Rotation, double HorizontalHalfTan, const FVector& Point)
{
	const FRotationMatrix Matrix(Rotation);
	const FVector ToPoint = Point - CameraLocation;
	const double Depth = FVector::DotProduct(ToPoint, Matrix.GetUnitAxis(EAxis::X));
	if (Depth < MinViewDepth || HorizontalHalfTan <= 0.0)
	{
		return TOptional<double>();
	}
	return 0.5 + 0.5 * (FVector::DotProduct(ToPoint, Matrix.GetUnitAxis(EAxis::Y)) / Depth) / HorizontalHalfTan;
}

double StepHeldYaw(const FBFLockOnYawStepQuery& Query)
{
	const double Lead = Query.LeadDegreesPerSecond * Query.DeltaSeconds;
	const double Delta = FMath::FindDeltaAngleDegrees(Query.HeldYaw + Lead, Query.FramedYaw);
	const double Alpha = 1.0 - FMath::Exp(-Query.DampingFactor * Query.Engagement * Query.DeltaSeconds);
	double Step = Lead + Delta * Alpha;
	if (Query.MaxDegreesPerSecond > 0.0)
	{
		const double MaxStep = Query.MaxDegreesPerSecond * Query.DeltaSeconds;
		Step = FMath::Clamp(Step, -MaxStep, MaxStep);
	}
	return FRotator::NormalizeAxis(Query.HeldYaw + Step);
}

double GetEngagement(double SecondsOutside, double ReengageSeconds)
{
	return ReengageSeconds > 0.0 ? FMath::Clamp(SecondsOutside / ReengageSeconds, 0.0, 1.0) : 1.0;
}

double GetYawRateCap(double CloseCap, double FarCap, double FarAlpha)
{
	if (CloseCap <= 0.0)
	{
		return FarCap;
	}
	if (FarCap > 0.0)
	{
		return FMath::Lerp(CloseCap, FarCap, FarAlpha);
	}
	return FarAlpha < 1.0 ? CloseCap / (1.0 - FarAlpha) : 0.0;
}

}
