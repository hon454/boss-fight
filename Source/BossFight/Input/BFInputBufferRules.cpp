#include "Input/BFInputBufferRules.h"

#include "Input/BFInputBuffer.h"

namespace BFInputBufferRules
{
	bool IsBlocked(const FGameplayTagContainer& OwnedTags, const FBFInputCancelPolicy& Policy)
	{
		return OwnedTags.HasAny(Policy.BlockingTags) && !OwnedTags.HasAny(Policy.CancelWindowTags);
	}

	EBFBufferedInputDecision DecideInput(const FGameplayTagContainer& OwnedTags, const FBFInputCancelPolicy& Policy, bool bCanPayCost)
	{
		if (!bCanPayCost)
		{
			return EBFBufferedInputDecision::Drop;
		}
		return IsBlocked(OwnedTags, Policy) ? EBFBufferedInputDecision::Hold : EBFBufferedInputDecision::Execute;
	}

	FGameplayTagContainer GetNoExpiryWhileTags(const FGameplayTagContainer& OwnedTags, const FBFInputCancelPolicy& Policy)
	{
		if (!OwnedTags.HasAny(Policy.InputWindowTags) || !IsBlocked(OwnedTags, Policy))
		{
			return FGameplayTagContainer();
		}
		return OwnedTags.Filter(Policy.BlockingTags);
	}

	FGameplayTagContainer KeepNoExpiryWhileTags(const FGameplayTagContainer& OwnedTags, const FBFInputCancelPolicy& Policy, const FBFBufferedInput& Input)
	{
		if (!Input.WaitsForCancelWindow() || !IsBlocked(OwnedTags, Policy) || OwnedTags.HasAny(Input.NoExpiryWhileTags))
		{
			return Input.NoExpiryWhileTags;
		}
		return FGameplayTagContainer();
	}

	EBFBufferedInputDecision DecideStoredInput(const FGameplayTagContainer& OwnedTags, const FBFInputCancelPolicy& Policy, bool bCanPayCost, const FBFBufferedInput& Input, double NowSeconds, double ValidSeconds)
	{
		if (!Input.WaitsForCancelWindow() && IsExpired(Input.PressedSeconds, NowSeconds, ValidSeconds))
		{
			return EBFBufferedInputDecision::Expire;
		}
		return DecideInput(OwnedTags, Policy, bCanPayCost);
	}

	bool IsExpired(double PressedSeconds, double NowSeconds, double ValidSeconds)
	{
		return NowSeconds - PressedSeconds > ValidSeconds;
	}

	bool IsHeldForCancelWindow(const TOptional<FBFBufferedInput>& Stored, const FGameplayTag& InputTag)
	{
		return Stored.IsSet() && Stored->WaitsForCancelWindow() && Stored->InputTag.MatchesTagExact(InputTag);
	}

	bool ShouldMoveInputEndAction(bool bHasMoveInput, const FGameplayTagContainer& OwnedTags, const FGameplayTag& MoveCancelWindowTag, bool bFollowUpQueued)
	{
		return bHasMoveInput && !bFollowUpQueued && MoveCancelWindowTag.IsValid() && OwnedTags.HasTag(MoveCancelWindowTag);
	}
}
