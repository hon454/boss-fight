#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

enum class EBFStaminaRegenHoldChange : uint8
{
	None,
	Begin,
	End
};

namespace BFStaminaRules
{
	inline bool CanSpend(float Current)
	{
		return Current > 0.f;
	}

	BOSSFIGHT_API bool IsCostWaived(int32 WaiveOverride, bool bWaivedByDefault);
	BOSSFIGHT_API float GetLowerBound(float CurrentStamina, float ActiveFloor);
	BOSSFIGHT_API float ClampStamina(float NewStamina, float CurrentStamina, float MaxStamina, float ActiveFloor);
	BOSSFIGHT_API bool IsRegenHeld(const FGameplayTagContainer& OwnedTags, const FGameplayTagContainer& RegenHoldTags);
	BOSSFIGHT_API EBFStaminaRegenHoldChange GetRegenHoldChange(bool bWasHeld, const FGameplayTagContainer& OwnedTags, const FGameplayTagContainer& RegenHoldTags);
}
