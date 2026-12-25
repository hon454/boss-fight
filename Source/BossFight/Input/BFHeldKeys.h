#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

// The keys the player holds down, from the raw key events, and the held keys kept inert: a kept key's repeats are dropped until it comes
// back up, so the game does not take it for a press. A new press of the key makes it live again.
class BOSSFIGHT_API FBFHeldKeys
{
public:
	// Returns true when the event is to be dropped. A repeat counts the key as held too, for a key held since before the tracking began.
	bool KeyDown(const FKey& Key, bool bRepeat);
	void KeyUp(const FKey& Key);
	// The application lost the focus, so a held key can come up unseen. The kept keys stay kept: a key held through it goes on repeating,
	// and a new press makes a kept key live again.
	void ForgetHeld() { Held.Reset(); }

	// Keeps inert those of the keys that are held now.
	void KeepHeldInert(TConstArrayView<FKey> Keys);

	bool IsHeld(const FKey& Key) const { return Held.Contains(Key); }
	bool IsInert(const FKey& Key) const { return Inert.Contains(Key); }
	const TSet<FKey>& GetHeldKeys() const { return Held; }
	const TSet<FKey>& GetInertKeys() const { return Inert; }

private:
	TSet<FKey> Held;
	TSet<FKey> Inert;
};
