#pragma once

#include "GameplayTagContainer.h"

namespace BFFlaskRules
{
	BOSSFIGHT_API bool HasCharge(float FlaskCharges);
	BOSSFIGHT_API bool CanStartFlask(const FGameplayTagContainer& OwnedTags, const FGameplayTagContainer& ActionTags, const FGameplayTag& FlaskCancelWindowTag);
	BOSSFIGHT_API bool CanChainDrink(const FGameplayTagContainer& OwnedTags, const FGameplayTag& ChainWindowTag, float FlaskCharges);
	BOSSFIGHT_API bool ShouldHeal(bool bHealedThisDrink, float FlaskCharges);
	BOSSFIGHT_API bool ShouldForceWalk(const FGameplayTagContainer& OwnedTags, const FGameplayTag& GuardTag, const FGameplayTag& RecoveringTag);
}
