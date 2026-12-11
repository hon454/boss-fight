#include "Combat/BFHitReactionRules.h"

#include "Combat/BFAttackDefinition.h"

namespace BFHitReactionRules
{
	EBFHitGrade GetHitGrade(const UObject* SourceObject)
	{
		const UBFAttackDefinition* Attack = Cast<UBFAttackDefinition>(SourceObject);
		return Attack ? Attack->HitGrade : EBFHitGrade::Stagger;
	}

	FBFHitGradeReaction SelectGradeReaction(EBFHitGrade Grade, EBFHitDirection HitDirection)
	{
		switch (Grade)
		{
		case EBFHitGrade::SmallBlow:
			return { Grade, EBFHitDirection::Front, true };
		case EBFHitGrade::LargeBlow:
			return { Grade, HitDirection, false };
		case EBFHitGrade::Faceplant:
			return { Grade, EBFHitDirection::Front, false };
		default:
			return { EBFHitGrade::Stagger, HitDirection, false };
		}
	}

	float GetYawToward(const FVector& VictimLocation, const FVector& AttackerLocation, float CurrentYaw)
	{
		const FVector ToAttacker = (AttackerLocation - VictimLocation).GetSafeNormal2D();
		return ToAttacker.IsNearlyZero() ? CurrentYaw : FRotator::NormalizeAxis(ToAttacker.Rotation().Yaw);
	}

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
