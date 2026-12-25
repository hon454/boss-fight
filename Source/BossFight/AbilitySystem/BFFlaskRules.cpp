#include "AbilitySystem/BFFlaskRules.h"

namespace BFFlaskRules
{
	bool HasCharge(float FlaskCharges)
	{
		return FlaskCharges >= 1.f;
	}

	EBFFlaskFill GetFill(float FlaskCharges, float MaxFlaskCharges)
	{
		if (!HasCharge(FlaskCharges) || MaxFlaskCharges <= 0.f)
		{
			return EBFFlaskFill::Empty;
		}
		if (FlaskCharges >= MaxFlaskCharges)
		{
			return EBFFlaskFill::Full;
		}
		return FlaskCharges * 2.f >= MaxFlaskCharges ? EBFFlaskFill::Half : EBFFlaskFill::Quarter;
	}

	bool CanStartFlask(const FGameplayTagContainer& OwnedTags, const FGameplayTagContainer& ActionTags, const FGameplayTag& FlaskCancelWindowTag)
	{
		if (!OwnedTags.HasAny(ActionTags))
		{
			return true;
		}
		return FlaskCancelWindowTag.IsValid() && OwnedTags.HasTagExact(FlaskCancelWindowTag);
	}

	EBFFlaskPress DecideFlaskPress(bool bFlaskInHand, bool bHeldBeforeChainOpen, float FlaskCharges)
	{
		if (!HasCharge(FlaskCharges))
		{
			return EBFFlaskPress::Refuse;
		}
		if (!bFlaskInHand)
		{
			return EBFFlaskPress::DrawAgain;
		}
		return bHeldBeforeChainOpen ? EBFFlaskPress::ChainDrink : EBFFlaskPress::Refuse;
	}

	bool IsNextDrinkWaiting(bool bPressHeldForChain, bool bHealedThisDrink, float FlaskCharges)
	{
		return bPressHeldForChain && HasCharge(FlaskCharges - (bHealedThisDrink ? 0.f : 1.f));
	}

	bool ShouldShowChainMotion(const FBFFlaskChainMotionInput& Input)
	{
		if (Input.MontagePosition >= Input.ChainOpenPosition)
		{
			return false;
		}
		if (Input.MontagePosition < Input.JoinPosition)
		{
			return Input.bChainedDrink;
		}
		return Input.bNextDrinkWaits || (Input.bChainedDrink && Input.MontagePosition < Input.LeavePosition);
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
