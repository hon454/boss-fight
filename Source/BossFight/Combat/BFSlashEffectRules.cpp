#include "Combat/BFSlashEffectRules.h"

#include "Engine/HitResult.h"

FVector BFSlashEffectRules::GetCutDirection(const FHitResult* Hit, const FVector& Fallback)
{
	const FVector Travel = Hit ? FVector(Hit->TraceEnd - Hit->TraceStart) : FVector::ZeroVector;
	return Travel.GetSafeNormal(UE_KINDA_SMALL_NUMBER, Fallback.GetSafeNormal(UE_KINDA_SMALL_NUMBER, FVector::ForwardVector));
}

FTransform BFSlashEffectRules::PlaceEffect(const FVector& HitPoint, const FVector& CutDirection, const FVector& AttackerLocation, const FVector& BodyCenter, const FBFSlashPlacement& Placement)
{
	const FVector ToAttacker = (AttackerLocation - HitPoint).GetSafeNormal();
	const FVector Location = FMath::Lerp(HitPoint, BodyCenter, Placement.TowardBodyCenter) + ToAttacker * Placement.TowardAttacker + FVector::UpVector * Placement.Up;
	const FVector Direction = FVector(CutDirection.X, CutDirection.Y, CutDirection.Z * Placement.VerticalScale) + ToAttacker * Placement.AttackerLean + FVector::UpVector * Placement.UpLean;
	const FVector AwayFromAttacker = (HitPoint - AttackerLocation).GetSafeNormal2D(UE_KINDA_SMALL_NUMBER, FVector::ForwardVector);
	return FTransform(FRotationMatrix::MakeFromXZ(Direction.GetSafeNormal(UE_KINDA_SMALL_NUMBER, AwayFromAttacker), FVector::UpVector).ToQuat(), Location);
}
