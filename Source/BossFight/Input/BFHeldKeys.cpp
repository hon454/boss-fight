#include "Input/BFHeldKeys.h"

bool FBFHeldKeys::KeyDown(const FKey& Key, bool bRepeat)
{
	Held.Add(Key);
	if (!bRepeat)
	{
		Inert.Remove(Key);
		return false;
	}
	return Inert.Contains(Key);
}

void FBFHeldKeys::KeyUp(const FKey& Key)
{
	Held.Remove(Key);
	Inert.Remove(Key);
}

void FBFHeldKeys::KeepHeldInert(TConstArrayView<FKey> Keys)
{
	for (const FKey& Key : Keys)
	{
		if (Held.Contains(Key))
		{
			Inert.Add(Key);
		}
	}
}
