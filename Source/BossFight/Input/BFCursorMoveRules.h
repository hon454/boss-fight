#pragma once

#include "CoreMinimal.h"

namespace BFCursorMoveRules
{
	// No mouse moves this far between two of its events: a fast flick on a high-resolution mouse is a few thousand pixels, and the widest
	// desktop of many screens is tens of thousands. The switch to the pad moves about 2^31: CommonInput gives the cursor user a new Slate
	// stand-in cursor (FFauxSlateCursor), which starts at the lowest int32 on both axes, and at once moves it to the focused widget
	// (UCommonInputSubsystem::UpdateCursorPosition) with a mouse move event from there.
	constexpr float MaxMouseStep = 1.0e6f;

	BOSSFIGHT_API bool IsBeyondAnyMouse(const FVector2f& Delta);
	// A captor of the cursor adds the move's delta to its own (FSceneViewport turns the camera by it), so a move beyond any mouse is
	// dropped while the cursor is captured. Without a captor the move only places the cursor, and Slate gets it.
	BOSSFIGHT_API bool ShouldDrop(bool bCursorCaptured, const FVector2f& Delta);
}
