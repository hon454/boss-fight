#include "Input/BFInputBuffer.h"

void FBFInputBuffer::Store(const FGameplayTag& InputTag, double PressedSeconds, const FGameplayTagContainer& NoExpiryWhileTags)
{
	FBFBufferedInput Input;
	Input.InputTag = InputTag;
	Input.PressedSeconds = PressedSeconds;
	Input.NoExpiryWhileTags = NoExpiryWhileTags;
	Stored = Input;
}

void FBFInputBuffer::SetNoExpiryWhileTags(const FGameplayTagContainer& NoExpiryWhileTags)
{
	if (Stored.IsSet())
	{
		Stored->NoExpiryWhileTags = NoExpiryWhileTags;
	}
}

bool FBFInputBuffer::MarkReleased(const FGameplayTag& InputTag)
{
	if (!Stored.IsSet() || Stored->bReleased || !Stored->InputTag.MatchesTagExact(InputTag))
	{
		return false;
	}
	Stored->bReleased = true;
	return true;
}

TOptional<FBFBufferedInput> FBFInputBuffer::Take()
{
	TOptional<FBFBufferedInput> Input = MoveTemp(Stored);
	Stored.Reset();
	return Input;
}

void FBFInputBuffer::Clear()
{
	Stored.Reset();
}
