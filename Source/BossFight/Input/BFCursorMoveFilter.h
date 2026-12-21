#pragma once

#include "Framework/Application/IInputProcessor.h"

// Drops the mouse move of the switch to the pad while the cursor is captured (BFCursorMoveRules), before the game viewport adds it to the
// camera's mouse delta. CommonUI keeps the viewport's capture on the frame a pad button opens a menu, so the move reached the camera.
class BOSSFIGHT_API FBFCursorMoveFilter : public IInputProcessor
{
public:
	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}
	virtual bool HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
	virtual const TCHAR* GetDebugName() const override { return TEXT("BFCursorMoveFilter"); }
};
