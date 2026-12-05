#include "Combat/BFLockOnTargeting.h"

#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

namespace BFLockOnTargeting
{

int32 SelectTarget(const FBFLockOnQuery& Query, TConstArrayView<FVector> PointLocations)
{
	const FVector ViewDirection = Query.ViewDirection.GetSafeNormal();
	int32 BestIndex = INDEX_NONE;
	float BestAngle = 0.f;
	float BestDistanceSquared = 0.f;

	for (int32 Index = 0; Index < PointLocations.Num(); ++Index)
	{
		const FVector& Point = PointLocations[Index];
		const float DistanceSquared = FVector::DistSquared(Query.PlayerLocation, Point);
		if (DistanceSquared > FMath::Square(Query.MaxDistance))
		{
			continue;
		}

		const FVector ToPoint = (Point - Query.ViewLocation).GetSafeNormal();
		const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(ViewDirection, ToPoint), -1.f, 1.f)));
		if (Angle > Query.MaxViewAngleDegrees)
		{
			continue;
		}

		const bool bSameAngle = BestIndex != INDEX_NONE && FMath::IsNearlyEqual(Angle, BestAngle);
		const bool bBetter = BestIndex == INDEX_NONE
			|| (!bSameAngle && Angle < BestAngle)
			|| (bSameAngle && DistanceSquared < BestDistanceSquared);
		if (bBetter)
		{
			BestIndex = Index;
			BestAngle = Angle;
			BestDistanceSquared = DistanceSquared;
		}
	}
	return BestIndex;
}

bool IsBeyondBreakDistance(const FVector& PlayerLocation, const FVector& PointLocation, float BreakDistance)
{
	return FVector::DistSquared(PlayerLocation, PointLocation) > FMath::Square(BreakDistance);
}

float TurnYawToward(float CurrentYaw, float TargetYaw, float TurnSpeed, float DeltaSeconds)
{
	const float Delta = FMath::FindDeltaAngleDegrees(CurrentYaw, TargetYaw);
	const float Alpha = 1.f - FMath::Exp(-TurnSpeed * DeltaSeconds);
	return FRotator::NormalizeAxis(CurrentYaw + Delta * Alpha);
}

const USkeletalMeshComponent* FindPointMesh(const AActor& Target, FName PointName)
{
	if (PointName.IsNone())
	{
		return nullptr;
	}
	const USkeletalMeshComponent* Mesh = Target.FindComponentByClass<USkeletalMeshComponent>();
	return Mesh && Mesh->DoesSocketExist(PointName) ? Mesh : nullptr;
}

FVector GetPointLocation(const AActor& Target, FName PointName)
{
	const USkeletalMeshComponent* Mesh = FindPointMesh(Target, PointName);
	return Mesh ? Mesh->GetSocketLocation(PointName) : Target.GetActorLocation();
}

}
