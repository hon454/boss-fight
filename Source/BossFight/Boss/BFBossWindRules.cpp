#include "Boss/BFBossWindRules.h"

float BFBossWindRules::GetHeightShare(const FBFBossWindHeight& Limits, double Height)
{
	return static_cast<float>(1.0 - FMath::SmoothStep(static_cast<double>(Limits.WholeBelow), static_cast<double>(Limits.NoneAbove), Height));
}

FBFBossWindGust BFBossWindRules::MakeGust(const FBFBossWindShape& Shape, const FBFBossWindHeight& Limits, const FVector& Source, double FloorZ, const FVector& Facing)
{
	FBFBossWindGust Gust;
	Gust.Origin = FVector(Source.X, Source.Y, FloorZ);
	Gust.Forward = FVector2D(Facing).GetSafeNormal() * Shape.ForwardShare;
	Gust.Speed = Shape.Speed * GetHeightShare(Limits, Source.Z - FloorZ);
	Gust.Reach = Shape.Reach;
	return Gust;
}

FVector BFBossWindRules::GetWind(const FBFBossWindGust& Gust, const FBFBossWindWave& Wave, const FVector& Location)
{
	const FVector Way = Location - Gust.Origin;
	const double Distance = FMath::Max(Way.Length(), 1.0);
	const double Seconds = Gust.Age - Distance / Wave.FrontSpeed;
	const double Pulse = FMath::SmoothStep(0.0, static_cast<double>(Wave.RiseSeconds), Seconds)
		* (1.0 - FMath::SmoothStep(static_cast<double>(Wave.RiseSeconds), static_cast<double>(Wave.RiseSeconds) + Wave.FallSeconds, Seconds));
	const double Near = FMath::Clamp(1.0 - Distance / FMath::Max(Gust.Reach, 1.f), 0.0, 1.0);
	const FVector2D Direction = FVector2D(Way) / Distance * (1.0 - Gust.Forward.Length()) + Gust.Forward;
	return FVector(Direction * Gust.Speed * Near * Near * Pulse, 0.0);
}

FVector BFBossWindRules::GetWind(TConstArrayView<FBFBossWindGust> Gusts, const FBFBossWindWave& Wave, const FVector& Location)
{
	FVector Wind = FVector::ZeroVector;
	for (const FBFBossWindGust& Gust : Gusts)
	{
		Wind += GetWind(Gust, Wave, Location);
	}
	return Wind;
}

bool BFBossWindRules::IsOver(const FBFBossWindGust& Gust, const FBFBossWindWave& Wave)
{
	return Gust.Age >= Wave.RiseSeconds + Wave.FallSeconds + Gust.Reach / Wave.FrontSpeed;
}

void BFBossWindRules::Advance(TArray<FBFBossWindGust>& Gusts, const FBFBossWindWave& Wave, float DeltaSeconds)
{
	for (FBFBossWindGust& Gust : Gusts)
	{
		Gust.Age += DeltaSeconds;
	}
	Gusts.RemoveAll([&Wave](const FBFBossWindGust& Gust) { return IsOver(Gust, Wave); });
}

void BFBossWindRules::Add(TArray<FBFBossWindGust>& Gusts, const FBFBossWindGust& Gust)
{
	if (Gusts.Num() >= MaxGusts)
	{
		Gusts.RemoveAt(0);
	}
	Gusts.Add(Gust);
}
