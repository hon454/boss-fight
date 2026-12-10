#include "AbilitySystem/BFFlaskRules.h"

namespace BFFlaskRules
{
	bool HasCharge(float FlaskCharges)
	{
		return FlaskCharges >= 1.f;
	}

	bool CanStartFlask(const FGameplayTagContainer& OwnedTags, const FGameplayTagContainer& ActionTags, const FGameplayTag& FlaskCancelWindowTag)
	{
		if (!OwnedTags.HasAny(ActionTags))
		{
			return true;
		}
		return FlaskCancelWindowTag.IsValid() && OwnedTags.HasTagExact(FlaskCancelWindowTag);
	}

	bool CanChainDrink(const FGameplayTagContainer& OwnedTags, const FGameplayTag& ChainWindowTag, float FlaskCharges)
	{
		return ChainWindowTag.IsValid() && OwnedTags.HasTagExact(ChainWindowTag) && HasCharge(FlaskCharges);
	}

	bool ShouldHeal(bool bHealedThisDrink, float FlaskCharges)
	{
		return !bHealedThisDrink && HasCharge(FlaskCharges);
	}

	bool ShouldForceWalk(const FGameplayTagContainer& OwnedTags, const FGameplayTag& GuardTag, const FGameplayTag& RecoveringTag)
	{
		return (GuardTag.IsValid() && OwnedTags.HasTag(GuardTag)) || (RecoveringTag.IsValid() && OwnedTags.HasTag(RecoveringTag));
	}
}
