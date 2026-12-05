#include "Character/BFPlayerMovementRules.h"

#include "AbilitySystem/BFGameplayTags.h"

namespace BFPlayerMovementRules
{
	bool HasMoveInput(const FVector2D& MoveInput)
	{
		return !MoveInput.IsNearlyZero();
	}

	bool IsWalkInput(const FVector2D& MoveInput, float WalkInputThreshold)
	{
		return HasMoveInput(MoveInput) && MoveInput.Size() < WalkInputThreshold;
	}

	bool IsSprintExhausted(bool bWasExhausted, bool bDodgeButtonHeld, float Stamina)
	{
		return bDodgeButtonHeld && (bWasExhausted || Stamina <= 0.f);
	}

	bool ShouldSprint(bool bLongHolding, bool bHasMoveInput, bool bExhausted)
	{
		return bLongHolding && bHasMoveInput && !bExhausted;
	}

	FGameplayTag SelectDodgeInputTag(bool bHasMoveInput)
	{
		return bHasMoveInput ? BFGameplayTags::InputTag_Dodge_DodgeRoll : BFGameplayTags::InputTag_Dodge_Backstep;
	}
}
