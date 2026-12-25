#pragma once

#include "Combat/BFAttackDefinition.h"
#include "GameplayTagContainer.h"

enum class EBFGuardOutcome : uint8
{
	GuardHit,
	GuardBreak
};

struct FBFGuardStaminaResult
{
	float NewStamina = 0.f;
	EBFGuardOutcome Outcome = EBFGuardOutcome::GuardHit;
};

namespace BFGuardRules
{
	BOSSFIGHT_API bool IsInGuardArc(float HitFromAngle, float GuardHalfAngle);
	BOSSFIGHT_API bool IsGuarding(const FGameplayTagContainer& OwnedTags, const FGameplayTag& GuardStateTag, float HitFromAngle, float GuardHalfAngle);
	BOSSFIGHT_API bool CanStartGuard(const FGameplayTagContainer& OwnedTags, const FGameplayTagContainer& ActionTags, const FGameplayTag& GuardCancelWindowTag);
	// The later press wins: a held guard waits only for a queued follow-up (a chain drink) that was pressed after it.
	BOSSFIGHT_API bool ShouldRaiseHeldGuard(const TOptional<double>& GuardPressedSeconds, const FGameplayTagContainer& OwnedTags, const FGameplayTag& GuardStateTag, const TOptional<double>& FollowUpPressedSeconds);
	BOSSFIGHT_API float GetGuardStaminaFloor(float MaxStamina, float GuardStaminaFloorScale);
	BOSSFIGHT_API EBFGuardHitSize SelectGuardHitSize(EBFHitGrade Grade, EBFGuardHitSize AttackGuardHitSize);
	BOSSFIGHT_API FBFGuardStaminaResult ResolveGuardStamina(float StaminaBefore, float GuardStaminaCost, bool bCostWaived, float GuardStaminaFloor);
}
