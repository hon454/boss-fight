#include "Input/BFCursorHolder.h"

#include "BossFight.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "GenericPlatform/GenericWindow.h"
#include "GenericPlatform/ICursor.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWindow.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace BFCursorHolder
{
#if PLATFORM_WINDOWS
	FIntRect ToIntRect(const RECT& Rect)
	{
		return FIntRect(Rect.left, Rect.top, Rect.right, Rect.bottom);
	}

	TOptional<FIntRect> FindClip()
	{
		RECT Clip;
		return ::GetClipCursor(&Clip) ? ToIntRect(Clip) : TOptional<FIntRect>();
	}

	// A fullscreen window can be smaller than the screen it fills, and Slate then clips to the screen (FSlateUser::LockCursorInternal).
	TOptional<FIntRect> FindWindowArea(const FGenericWindow& Window)
	{
		const HWND Handle = static_cast<HWND>(Window.GetOSWindowHandle());
		if (Window.GetWindowMode() != EWindowMode::Windowed)
		{
			MONITORINFO Monitor = {};
			Monitor.cbSize = sizeof(Monitor);
			return ::GetMonitorInfo(::MonitorFromWindow(Handle, MONITOR_DEFAULTTONEAREST), &Monitor) ? ToIntRect(Monitor.rcMonitor) : TOptional<FIntRect>();
		}
		RECT Client;
		if (!::GetClientRect(Handle, &Client))
		{
			return {};
		}
		::MapWindowPoints(Handle, nullptr, reinterpret_cast<POINT*>(&Client), 2);
		return ToIntRect(Client);
	}

	void Clip(ICursor& Cursor, const FIntRect& Area)
	{
		const RECT Rect = { Area.Min.X, Area.Min.Y, Area.Max.X, Area.Max.Y };
		Cursor.Lock(&Rect);
	}
#else
	TOptional<FIntRect> FindClip()
	{
		return {};
	}

	TOptional<FIntRect> FindWindowArea(const FGenericWindow& Window)
	{
		return {};
	}

	void Clip(ICursor& Cursor, const FIntRect& Area)
	{
	}
#endif
}

FBFCursorHolder::FBFCursorHolder(ULocalPlayer& InLocalPlayer)
	: LocalPlayer(&InLocalPlayer)
{
}

void FBFCursorHolder::Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor)
{
	UGameViewportClient* Client = LocalPlayer.IsValid() ? LocalPlayer->ViewportClient : nullptr;
	const TSharedPtr<SViewport> Viewport = Client ? Client->GetGameViewportWidget() : nullptr;
	const TSharedPtr<SWindow> Window = Client ? Client->GetWindow() : nullptr;
	const TSharedPtr<const FGenericWindow> NativeWindow = Window ? Window->GetNativeWindow() : nullptr;
	const TSharedPtr<const FSlateUser> User = LocalPlayer.IsValid() ? LocalPlayer->GetSlateUser() : nullptr;
	if (!Viewport || !NativeWindow || !User)
	{
		return;
	}
	const TOptional<FIntRect> Clip = BFCursorHolder::FindClip();
	const TOptional<FIntRect> Area = BFCursorHolder::FindWindowArea(*NativeWindow);
	FBFCursorHoldState State;
	State.bGameTakesInput = Client->IsInPermanentCapture() && !Client->IgnoreInput();
	State.bWindowInFront = SlateApp.IsActive() && NativeWindow->IsForegroundWindow();
	State.bCaptured = User->DoesWidgetHaveCursorCapture(Viewport);
	State.bClipped = !Clip || !Area || BFCursorHoldRules::IsClippedTo(*Clip, *Area);
	if (LastLogged != State)
	{
		LastLogged = State;
		UE_LOG(LogBossFight, Log, TEXT("BFCursorHold game=%d front=%d captured=%d clipped=%d clip=%s window=%s frame=%llu"), State.bGameTakesInput ? 1 : 0,
			State.bWindowInFront ? 1 : 0, State.bCaptured ? 1 : 0, State.bClipped ? 1 : 0, Clip ? *Clip->ToString() : TEXT("none"), Area ? *Area->ToString() : TEXT("none"),
			GFrameCounter);
	}
	State.bWasHeld = bHeld;
	bHeld = State.bGameTakesInput && State.bWindowInFront;

	switch (BFCursorHoldRules::FindAction(State))
	{
	case EBFCursorHoldAction::Capture:
		TakeCapture(Viewport.ToSharedRef());
		break;
	case EBFCursorHoldAction::Clip:
		BFCursorHolder::Clip(*Cursor, *Area);
		break;
	case EBFCursorHoldAction::Release:
		Cursor->Lock(nullptr);
		break;
	case EBFCursorHoldAction::None:
		break;
	}
}

// As UCommonUIActionRouterBase::ApplyUIInputConfig takes it for the game's input config. The engine carries the operations out in this frame.
void FBFCursorHolder::TakeCapture(const TSharedRef<SViewport>& Viewport) const
{
	FReply& Operations = LocalPlayer->GetSlateOperations();
	Operations.UseHighPrecisionMouseMovement(Viewport);
	Operations.SetUserFocus(Viewport);
	Operations.LockMouseToWidget(Viewport);
}
