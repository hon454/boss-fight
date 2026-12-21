#include "Input/BFCursorMoveFilter.h"

#include "BossFight.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "Input/BFCursorMoveRules.h"
#include "Input/Events.h"

bool FBFCursorMoveFilter::HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	const FVector2f Delta = MouseEvent.GetCursorDelta();
	if (!BFCursorMoveRules::IsBeyondAnyMouse(Delta))
	{
		return false;
	}
	const TSharedPtr<const FSlateUser> User = SlateApp.GetUser(MouseEvent.GetUserIndex());
	const bool bCaptured = User && User->HasCursorCapture();
	const bool bDrop = BFCursorMoveRules::ShouldDrop(bCaptured, Delta);
	UE_LOG(LogBossFight, Log, TEXT("BFCursorMove beyond any mouse frame=%llu user=%d delta=%s to=%s captured=%d dropped=%d"), GFrameCounter, MouseEvent.GetUserIndex(),
		*Delta.ToString(), *MouseEvent.GetScreenSpacePosition().ToString(), bCaptured ? 1 : 0, bDrop ? 1 : 0);
	return bDrop;
}
