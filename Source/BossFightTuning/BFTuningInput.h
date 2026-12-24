#pragma once

#include "CoreMinimal.h"

class ABFPlayerController;
class UWorld;

// Who the mouse and the keys belong to while the tuning panel is open. The panel has no input layer of its own (SlateIM), so this
// puts CommonUI's input config aside and gives it back: the player character hears nothing, the cursor is free, and the fight goes on.
class FBFTuningInput
{
public:
	void Update(const UWorld& World, bool bPanelWantsControl);
	bool HasControl() const { return bHasControl; }
	static bool IsMenuOpen(const UWorld& World);

private:
	bool bHasControl = false;
};
