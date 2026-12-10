#pragma once

#include "GameplayTagContainer.h"

enum class EBFFlaskPress : uint8
{
	ChainDrink,
	DrawAgain,
	Refuse
};

namespace BFFlaskRules
{
	BOSSFIGHT_API bool HasCharge(float FlaskCharges);
	BOSSFIGHT_API bool CanStartFlask(const FGameplayTagContainer& OwnedTags, const FGameplayTagContainer& ActionTags, const FGameplayTag& FlaskCancelWindowTag);
	// A chain drink needs a press the input buffer held from before the chain opens (State.InputWindow.Flask, 1.65 s). A press made
	// later while the bottle is still in the hand never chains; the buffer keeps it until the bottle is put away and it draws again.
	BOSSFIGHT_API EBFFlaskPress DecideFlaskPress(bool bFlaskInHand, bool bHeldBeforeChainOpen, float FlaskCharges);
	BOSSFIGHT_API bool ShouldHeal(bool bHealedThisDrink, float FlaskCharges);
	BOSSFIGHT_API bool ShouldForceWalk(const FGameplayTagContainer& OwnedTags, const FGameplayTag& GuardTag, const FGameplayTag& RecoveringTag);
}
