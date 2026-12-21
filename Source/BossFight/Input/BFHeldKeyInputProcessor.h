#pragma once

#include "Framework/Application/IInputProcessor.h"
#include "Input/BFHeldKeys.h"

// Reads one Slate user's key and mouse button events before Slate and the game get them, so it knows the keys held down in every input
// mode. The game's player input does not: CommonUI keeps every event from it while a menu takes the input (UCommonUIActionRouterBase::
// ProcessInput gives BlockGameInput). It drops the repeats of a key kept inert (FBFHeldKeys).
class BOSSFIGHT_API FBFHeldKeyInputProcessor : public IInputProcessor
{
public:
	explicit FBFHeldKeyInputProcessor(int32 InUserIndex) : UserIndex(InUserIndex) {}

	FBFHeldKeys& GetKeys() { return Keys; }
	const FBFHeldKeys& GetKeys() const { return Keys; }

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override;
	virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override;
	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
	virtual bool HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
	virtual bool HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
	// Slate sends no key up for a key let go while another application has the focus (FSlateApplication::ProcessApplicationActivationEvent).
	void HandleApplicationActivationChanged(bool bActive);
	virtual const TCHAR* GetDebugName() const override { return TEXT("BFHeldKeyInputProcessor"); }

private:
	int32 UserIndex = 0;
	FBFHeldKeys Keys;
};
