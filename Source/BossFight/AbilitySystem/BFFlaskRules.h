#pragma once

#include "GameplayTagContainer.h"

enum class EBFFlaskPress : uint8
{
	ChainDrink,
	DrawAgain,
	Refuse
};

// How full the Flask icon on the HUD looks.
enum class EBFFlaskFill : uint8
{
	Empty,
	Quarter,
	Half,
	Full
};

struct FBFFlaskChainMotionInput
{
	float MontagePosition = 0.f;
	float JoinPosition = 0.f;
	float LeavePosition = 0.f;
	float ChainOpenPosition = 0.f;
	bool bChainedDrink = false;
	bool bNextDrinkWaits = false;
};

namespace BFFlaskRules
{
	BOSSFIGHT_API bool HasCharge(float FlaskCharges);
	BOSSFIGHT_API bool CanStartFlask(const FGameplayTagContainer& OwnedTags, const FGameplayTagContainer& ActionTags, const FGameplayTag& FlaskCancelWindowTag);
	// A chain drink needs a press the input buffer held from before the chain opens (State.InputWindow.Flask, FlaskChainOpen). A press made
	// later while the bottle is still in the hand never chains; the buffer keeps it until the bottle is put away and it draws again.
	BOSSFIGHT_API EBFFlaskPress DecideFlaskPress(bool bFlaskInHand, bool bHeldBeforeChainOpen, float FlaskCharges);
	// Full only at the maximum, Half from half the maximum, Quarter for any charge below that, Empty at 0.
	BOSSFIGHT_API EBFFlaskFill GetFill(float FlaskCharges, float MaxFlaskCharges);
	// Until its heal, the running drink still has its own charge to spend.
	BOSSFIGHT_API bool IsNextDrinkWaiting(bool bPressHeldForChain, bool bHealedThisDrink, float FlaskCharges);
	// Only the drink clip draws the bottle and puts it away.
	BOSSFIGHT_API bool ShouldShowChainMotion(const FBFFlaskChainMotionInput& Input);
	BOSSFIGHT_API bool ShouldHeal(bool bHealedThisDrink, float FlaskCharges);
	BOSSFIGHT_API bool ShouldForceWalk(const FGameplayTagContainer& OwnedTags, const FGameplayTag& GuardTag, const FGameplayTag& RecoveringTag);
}
