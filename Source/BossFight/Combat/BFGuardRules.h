#pragma once

#include "Combat/BFAttackDefinition.h"
#include "GameplayTagContainer.h"

struct FBFBufferedInput;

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
	// A held guard waits for a queued follow-up (a chain drink). One that is still queued was pressed after the guard: the guard press drops an older one.
	BOSSFIGHT_API bool ShouldRaiseHeldGuard(bool bGuardHeld, const FGameplayTagContainer& OwnedTags, const FGameplayTag& GuardStateTag, bool bFollowUpQueued);
	// The guard is not buffered, so it cannot take the place of an older press by itself. An older roll or backstep stays.
	BOSSFIGHT_API bool DoesGuardReplaceInput(const TOptional<FBFBufferedInput>& Stored);
	BOSSFIGHT_API float GetGuardStaminaFloor(float MaxStamina, float GuardStaminaFloorScale);
	BOSSFIGHT_API EBFGuardHitSize SelectGuardHitSize(EBFHitGrade Grade, EBFGuardHitSize AttackGuardHitSize);
	BOSSFIGHT_API FBFGuardStaminaResult ResolveGuardStamina(float StaminaBefore, float GuardStaminaCost, bool bCostWaived, float GuardStaminaFloor);
}
