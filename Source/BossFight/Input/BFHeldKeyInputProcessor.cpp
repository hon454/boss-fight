#include "Input/BFHeldKeyInputProcessor.h"

#include "BossFight.h"
#include "Input/Events.h"

bool FBFHeldKeyInputProcessor::HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
{
	return InKeyEvent.GetUserIndex() == UserIndex && Keys.KeyDown(InKeyEvent.GetKey(), InKeyEvent.IsRepeat());
}

bool FBFHeldKeyInputProcessor::HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetUserIndex() == UserIndex)
	{
		Keys.KeyUp(InKeyEvent.GetKey());
	}
	return false;
}

// A mouse button does not repeat, so nothing of it is dropped. It is still counted, as a held button.
bool FBFHeldKeyInputProcessor::HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	if (MouseEvent.GetUserIndex() == UserIndex)
	{
		Keys.KeyDown(MouseEvent.GetEffectingButton(), false);
	}
	return false;
}

bool FBFHeldKeyInputProcessor::HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	if (MouseEvent.GetUserIndex() == UserIndex)
	{
		Keys.KeyUp(MouseEvent.GetEffectingButton());
	}
	return false;
}

bool FBFHeldKeyInputProcessor::HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	return HandleMouseButtonDownEvent(SlateApp, MouseEvent);
}

void FBFHeldKeyInputProcessor::HandleApplicationActivationChanged(bool bActive)
{
	if (!bActive)
	{
		Keys.ForgetHeld();
	}
	UE_LOG(LogBossFight, Log, TEXT("BFHeldKeys user=%d application active=%d"), UserIndex, bActive ? 1 : 0);
}
