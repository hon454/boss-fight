#include "Combat/BFHitReactionRules.h"

namespace BFHitReactionRules
{
	float GetHitFromAngle(const FVector& VictimLocation, float VictimYaw, const FVector& AttackerLocation)
	{
		const FVector ToAttacker = (AttackerLocation - VictimLocation).GetSafeNormal2D();
		if (ToAttacker.IsNearlyZero())
		{
			return 0.f;
		}
		return FRotator::NormalizeAxis(ToAttacker.Rotation().Yaw - VictimYaw);
	}

	EBFHitDirection SelectHitDirection(float HitFromAngle, float FrontLimit, float BackLimit)
	{
		const float Angle = FRotator::NormalizeAxis(HitFromAngle);
		const float AbsAngle = FMath::Abs(Angle);
		if (AbsAngle <= FrontLimit)
		{
			return EBFHitDirection::Front;
		}
		if (AbsAngle >= BackLimit)
		{
			return EBFHitDirection::Back;
		}
		return Angle > 0.f ? EBFHitDirection::Right : EBFHitDirection::Left;
	}

	bool CanStartDuringHitReaction(const FGameplayTagContainer& OwnedTags, const FGameplayTag& HitReactTag, const FGameplayTag& CancelWindowTag)
	{
		if (!OwnedTags.HasTagExact(HitReactTag))
		{
			return true;
		}
		return CancelWindowTag.IsValid() && OwnedTags.HasTagExact(CancelWindowTag);
	}
}
