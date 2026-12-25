#pragma once

#include "CoreMinimal.h"

struct FBFCursorHoldState
{
	// The game takes the input: the viewport captures the mouse permanently, so no menu, tuning panel or console is open.
	bool bGameTakesInput = false;
	bool bWindowInFront = false;
	bool bCaptured = false;
	bool bClipped = false;
	// The clip was the game's the last time it was looked at.
	bool bWasHeld = false;

	bool operator==(const FBFCursorHoldState&) const = default;
};

enum class EBFCursorHoldAction : uint8
{
	None,
	Capture,
	Clip,
	Release
};

namespace BFCursorHoldRules
{
	BOSSFIGHT_API EBFCursorHoldAction FindAction(const FBFCursorHoldState& State);
	// The clip keeps the cursor on the window. The system clips to the whole desktop when nothing holds the cursor.
	BOSSFIGHT_API bool IsClippedTo(const FIntRect& Clip, const FIntRect& Window);
}
