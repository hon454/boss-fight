#include "Input/BFCursorHoldRules.h"

EBFCursorHoldAction BFCursorHoldRules::FindAction(const FBFCursorHoldState& State)
{
	if (!State.bWindowInFront)
	{
		return EBFCursorHoldAction::None;
	}
	if (!State.bGameTakesInput)
	{
		return State.bWasHeld && State.bClipped ? EBFCursorHoldAction::Release : EBFCursorHoldAction::None;
	}
	if (!State.bCaptured)
	{
		return EBFCursorHoldAction::Capture;
	}
	return State.bClipped ? EBFCursorHoldAction::None : EBFCursorHoldAction::Clip;
}

bool BFCursorHoldRules::IsClippedTo(const FIntRect& Clip, const FIntRect& Window)
{
	return Clip.Min.X >= Window.Min.X && Clip.Min.Y >= Window.Min.Y && Clip.Max.X <= Window.Max.X && Clip.Max.Y <= Window.Max.Y;
}
