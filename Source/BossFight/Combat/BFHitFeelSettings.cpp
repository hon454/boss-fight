#include "Combat/BFHitFeelSettings.h"

float UBFHitFeelSettings::GetHitStopSeconds(EBFAttackWeight Weight) const
{
	const float* Seconds = HitStopSeconds.Find(Weight);
	return Seconds ? *Seconds : 0.f;
}

FVector UBFHitFeelSettings::GetHitShakeOffset(const FVector& Direction, float ElapsedSeconds, float DurationSeconds) const
{
	if (DurationSeconds <= 0.f || ElapsedSeconds >= DurationSeconds)
	{
		return FVector::ZeroVector;
	}
	const float Decay = 1.f - FMath::Max(ElapsedSeconds, 0.f) / DurationSeconds;
	return Direction * HitShakeAmplitude * Decay * FMath::Cos(UE_TWO_PI * HitShakeFrequency * ElapsedSeconds);
}
