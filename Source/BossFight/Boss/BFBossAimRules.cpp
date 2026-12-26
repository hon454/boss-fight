#include "Boss/BFBossAimRules.h"

#include "Boss/BFBossAim.h"

namespace BFBossAimRules
{
	FTransform PlanEnd(const FBFBossAim& Aim, const FTransform& ClipEnd, const FVector& Target, TFunctionRef<float(const FVector& Start, const FVector& Direction)> Room)
	{
		const FVector Pivot = ClipEnd.TransformPositionNoScale(Aim.Pivot);
		const FVector ToReach = FVector::VectorPlaneProject(ClipEnd.TransformPositionNoScale(Aim.Reach) - Pivot, FVector::UpVector);
		const FVector ToTarget = FVector::VectorPlaneProject(Target - Pivot, FVector::UpVector);
		if (ToReach.IsNearlyZero() || ToTarget.IsNearlyZero())
		{
			return ClipEnd;
		}

		const double Turn = FMath::Clamp(FMath::FindDeltaAngleDegrees(ToReach.Rotation().Yaw, ToTarget.Rotation().Yaw), -static_cast<double>(Aim.MaxTurn), static_cast<double>(Aim.MaxTurn));
		const FQuat Turned = FRotator(0.0, Turn, 0.0).Quaternion();
		FTransform End(Turned * ClipEnd.GetRotation(), Pivot + Turned.RotateVector(ClipEnd.GetLocation() - Pivot), ClipEnd.GetScale3D());

		const FVector Way = Turned.RotateVector(ToReach).GetSafeNormal();
		double Slide = FMath::Clamp(ToTarget.Size() - ToReach.Size(), -static_cast<double>(Aim.MaxShorter), static_cast<double>(Aim.MaxLonger));
		if (Slide > 0.0)
		{
			Slide = FMath::Min(Slide, static_cast<double>(Room(End.TransformPositionNoScale(Aim.Farthest), Way)));
		}
		End.AddToTranslation(Way * Slide);
		return End;
	}
}
