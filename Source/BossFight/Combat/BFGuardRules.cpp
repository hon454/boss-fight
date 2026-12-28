#include "Combat/BFGuardRules.h"

#include "AbilitySystem/BFGameplayTags.h"
#include "Input/BFInputBuffer.h"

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

	bool ShouldRaiseHeldGuard(bool bGuardHeld, const FGameplayTagContainer& OwnedTags, const FGameplayTag& GuardStateTag, bool bFollowUpQueued)
	{
		return bGuardHeld && !bFollowUpQueued && !OwnedTags.HasTagExact(GuardStateTag);
	}

	bool DoesGuardReplaceInput(const TOptional<FBFBufferedInput>& Stored)
	{
		return Stored.IsSet() && (Stored->InputTag.MatchesTagExact(BFGameplayTags::InputTag_Attack_Light) || Stored->InputTag.MatchesTagExact(BFGameplayTags::InputTag_Flask));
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
}
