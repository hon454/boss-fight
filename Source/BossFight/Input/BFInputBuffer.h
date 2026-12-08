#pragma once

#include "GameplayTagContainer.h"

struct FBFBufferedInput
{
	FGameplayTag InputTag;
	double PressedSeconds = 0.0;
	bool bReleased = false;
	FGameplayTagContainer NoExpiryWhileTags;

	bool WaitsForCancelWindow() const { return !NoExpiryWhileTags.IsEmpty(); }
};

class BOSSFIGHT_API FBFInputBuffer
{
public:
	void Store(const FGameplayTag& InputTag, double PressedSeconds, const FGameplayTagContainer& NoExpiryWhileTags = FGameplayTagContainer());
	void SetNoExpiryWhileTags(const FGameplayTagContainer& NoExpiryWhileTags);
	bool MarkReleased(const FGameplayTag& InputTag);
	TOptional<FBFBufferedInput> Take();
	void Clear();

	const TOptional<FBFBufferedInput>& GetStored() const { return Stored; }

private:
	TOptional<FBFBufferedInput> Stored;
};
