#pragma once

#include "GameplayTagContainer.h"

namespace BFPlayerMovementRules
{
	BOSSFIGHT_API bool HasMoveInput(const FVector2D& MoveInput);
	BOSSFIGHT_API bool IsWalkInput(const FVector2D& MoveInput, float WalkInputThreshold);
	BOSSFIGHT_API bool IsSprintExhausted(bool bWasExhausted, bool bDodgeButtonHeld, float Stamina);
	BOSSFIGHT_API bool ShouldSprint(bool bLongHolding, bool bHasMoveInput, bool bExhausted);
	BOSSFIGHT_API FGameplayTag SelectDodgeInputTag(bool bHasMoveInput);
}
