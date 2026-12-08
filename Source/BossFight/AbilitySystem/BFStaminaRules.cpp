#include "AbilitySystem/BFStaminaRules.h"

namespace BFStaminaRules
{
	bool IsCostWaived(int32 WaiveOverride, bool bWaivedByDefault)
	{
		return WaiveOverride < 0 ? bWaivedByDefault : WaiveOverride != 0;
	}

	bool IsRegenHeld(const FGameplayTagContainer& OwnedTags, const FGameplayTagContainer& RegenHoldTags)
	{
		return OwnedTags.HasAny(RegenHoldTags);
	}

	EBFStaminaRegenHoldChange GetRegenHoldChange(bool bWasHeld, const FGameplayTagContainer& OwnedTags, const FGameplayTagContainer& RegenHoldTags)
	{
		const bool bIsHeld = IsRegenHeld(OwnedTags, RegenHoldTags);
		if (bIsHeld == bWasHeld)
		{
			return EBFStaminaRegenHoldChange::None;
		}
		return bIsHeld ? EBFStaminaRegenHoldChange::Begin : EBFStaminaRegenHoldChange::End;
	}
}
