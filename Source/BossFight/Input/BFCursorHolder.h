#pragma once

#include "Framework/Application/IInputProcessor.h"
#include "Input/BFCursorHoldRules.h"

class SViewport;
class ULocalPlayer;

// Keeps the cursor in the game window while the game takes the input. Once a frame it looks at the viewport's mouse capture and at the
// system's cursor clip, and takes back the one that is gone. Slate takes both once and does not notice when something outside the game
// undoes them (UE 5.9):
// - FWindowsCursor::Tick sets the clip again for two seconds only. Later, FSlateUser::UpdateCursor does it when the viewport moves.
// - FSceneViewport::OnViewportActivated leaves the capture to the next click when the window comes back by a click on its title bar.
// With the pad in use, Slate locks a stand-in cursor (UCommonInputSubsystem) and leaves the system's clip behind when a menu opens, so the
// clip is let go here too.
class BOSSFIGHT_API FBFCursorHolder : public IInputProcessor
{
public:
	explicit FBFCursorHolder(ULocalPlayer& InLocalPlayer);

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override;
	virtual const TCHAR* GetDebugName() const override { return TEXT("BFCursorHolder"); }

private:
	void TakeCapture(const TSharedRef<SViewport>& Viewport) const;

	TWeakObjectPtr<ULocalPlayer> LocalPlayer;
	TOptional<FBFCursorHoldState> LastLogged;
	bool bHeld = false;
};
