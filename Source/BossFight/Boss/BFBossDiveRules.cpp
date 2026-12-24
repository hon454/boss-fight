#include "Boss/BFBossDiveRules.h"

#include "Boss/BFBossDive.h"

namespace BFBossDiveRules
{
	FBFBossDivePath PlanPath(const FBFBossDive& Dive, const FBFBossDiveTravel& Travel, const FVector& Root, const FVector& Facing, const FVector& Target,
		TFunctionRef<float(const FVector& Start, const FVector& Direction)> Room)
	{
		const FVector Ahead = Facing.GetSafeNormal2D();
		const FVector ToTarget = FVector::VectorPlaneProject(Target - Root, FVector::UpVector).GetClampedToMaxSize(Dive.MaxDistance);
		const double AheadOfRoot = FVector::DotProduct(ToTarget, Ahead);
		const FVector Beside = ToTarget - Ahead * AheadOfRoot;

		const FVector WayToImpact = Ahead * (FMath::Max(AheadOfRoot, static_cast<double>(Dive.MinDistance)) - Dive.ImpactReach) + Beside;
		const FVector ImpactDirection = WayToImpact.GetSafeNormal2D();
		const double ImpactTravel = ImpactDirection.IsZero() ? 0.0 : FMath::Min(WayToImpact.Size2D(), static_cast<double>(Room(Root, ImpactDirection)));

		FBFBossDivePath Path;
		Path.Impact = Root + ImpactDirection * ImpactTravel;
		const FVector Change = Path.Impact - (Root + Ahead * Travel.Impact);
		Path.Glide = Root + Ahead * Travel.Glide + Change * Dive.GlideShare;
		const float Slide = FMath::Min(FMath::Max(Travel.Stop - Travel.Impact, 0.f), Room(Path.Impact, Ahead));
		Path.Stop = Path.Impact + Ahead * Slide;
		return Path;
	}
}
