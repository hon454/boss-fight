#pragma once

#include "GameplayTagContainer.h"

struct FBFBufferedInput;

enum class EBFBufferedInputDecision : uint8
{
	Execute,
	Hold,
	Drop,
	Expire
};

struct FBFInputCancelPolicy
{
	FGameplayTagContainer BlockingTags;
	FGameplayTagContainer CancelWindowTags;
	FGameplayTagContainer InputWindowTags;

	bool IsBuffered() const { return !BlockingTags.IsEmpty(); }
};

namespace BFInputBufferRules
{
	BOSSFIGHT_API bool IsBlocked(const FGameplayTagContainer& OwnedTags, const FBFInputCancelPolicy& Policy);
	BOSSFIGHT_API EBFBufferedInputDecision DecideInput(const FGameplayTagContainer& OwnedTags, const FBFInputCancelPolicy& Policy, bool bCanPayCost);
	BOSSFIGHT_API FGameplayTagContainer GetNoExpiryWhileTags(const FGameplayTagContainer& OwnedTags, const FBFInputCancelPolicy& Policy);
	BOSSFIGHT_API FGameplayTagContainer KeepNoExpiryWhileTags(const FGameplayTagContainer& OwnedTags, const FBFInputCancelPolicy& Policy, const FBFBufferedInput& Input);
	BOSSFIGHT_API EBFBufferedInputDecision DecideStoredInput(const FGameplayTagContainer& OwnedTags, const FBFInputCancelPolicy& Policy, bool bCanPayCost, const FBFBufferedInput& Input, double NowSeconds, double ValidSeconds);
	BOSSFIGHT_API bool IsExpired(double PressedSeconds, double NowSeconds, double ValidSeconds);
	BOSSFIGHT_API bool IsHeldForCancelWindow(const TOptional<FBFBufferedInput>& Stored, const FGameplayTag& InputTag);
	// A queued follow-up of the current action (a chain drink) runs before move input can end the action.
	BOSSFIGHT_API bool ShouldMoveInputEndAction(bool bHasMoveInput, const FGameplayTagContainer& OwnedTags, const FGameplayTag& MoveCancelWindowTag, bool bFollowUpQueued);
}
