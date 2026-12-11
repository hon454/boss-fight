#include "Combat/BFGuardRules.h"

namespace BFGuardRules
{
	bool IsInGuardArc(float HitFromAngle, float GuardHalfAngle)
	{
		return FMath::Abs(FRotator::NormalizeAxis(HitFromAngle)) <= GuardHalfAngle;
	}

	bool IsGuarding(const FGameplayTagContainer& OwnedTags, const FGameplayTag& GuardStateTag, float HitFromAngle, float GuardHalfAngle)
	{
		return OwnedTags.HasTagExact(GuardStateTag) && IsInGuardArc(HitFromAngle, GuardHalfAngle);
	}

	bool CanStartGuard(const FGameplayTagContainer& OwnedTags, const FGameplayTagContainer& ActionTags, const FGameplayTag& GuardCancelWindowTag)
	{
		if (!OwnedTags.HasAny(ActionTags))
		{
			return true;
		}
		return GuardCancelWindowTag.IsValid() && OwnedTags.HasTagExact(GuardCancelWindowTag);
	}

	float GetGuardStaminaFloor(float MaxStamina, float GuardStaminaFloorScale)
	{
		return -FMath::Max(MaxStamina, 0.f) * FMath::Max(GuardStaminaFloorScale, 0.f);
	}

	EBFGuardHitSize SelectGuardHitSize(EBFHitGrade Grade, EBFGuardHitSize AttackGuardHitSize)
	{
		return Grade == EBFHitGrade::Stagger ? AttackGuardHitSize : EBFGuardHitSize::Large;
	}

	FBFGuardStaminaResult ResolveGuardStamina(float StaminaBefore, float GuardStaminaCost, bool bCostWaived, float GuardStaminaFloor)
	{
		FBFGuardStaminaResult Result;
		if (bCostWaived)
		{
			Result.NewStamina = StaminaBefore;
			return Result;
		}
		const float Cost = FMath::Max(GuardStaminaCost, 0.f);
		const float Floor = FMath::Min(GuardStaminaFloor, 0.f);
		Result.NewStamina = FMath::Max(StaminaBefore - Cost, FMath::Min(Floor, StaminaBefore));
		Result.Outcome = StaminaBefore <= 0.f || (Cost > 0.f && Result.NewStamina <= 0.f) ? EBFGuardOutcome::GuardBreak : EBFGuardOutcome::GuardHit;
		return Result;
	}

	FTransform GetShieldGuardOffset(const FTransform& RestSocketLocal, const FTransform& GuardSocketLocal)
	{
		return GuardSocketLocal.GetRelativeTransform(RestSocketLocal);
	}

	FTransform BlendShieldRelativeTransform(const FTransform& GuardOffset, float GuardAlpha)
	{
		FTransform Result;
		Result.Blend(FTransform::Identity, GuardOffset, FMath::Clamp(GuardAlpha, 0.f, 1.f));
		return Result;
	}
}
