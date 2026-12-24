#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "BossFight.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Docking/TabManager.h"
#include "Tests/AutomationCommon.h"
#include "Tests/BFTestCues.h"
#include "Widgets/SWindow.h"

namespace BFTestPIE
{
	inline UWorld* FindPIEWorld()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::PIE && Context.World())
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	// Loads the map in the editor and starts PIE on it, with the cue classes in. The latent commands queued after it wait until the match
	// has started.
	inline bool OpenMap(const FString& Map)
	{
		BFTestCues::FinishLoading();
		return AutomationOpenMap(Map);
	}

	// Asks the editor to end PIE the way the close button of the PIE window does. The editor's override on that window only requests
	// the end (UEditorEngine::RequestEndPlayMap), and the viewport stays attached until the session ends at the next tick. The Exit
	// console command detaches the viewport first, and the player's camera then ticks one frame without a player controller (an
	// engine ensure in GameplayCameras).
	inline bool RequestClosePIEWindow(FString& OutError)
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType != EWorldType::PIE || !Context.World())
			{
				continue;
			}
			const TSharedPtr<SWindow> Window = Context.GameViewport ? Context.GameViewport->GetWindow() : nullptr;
			if (!Window)
			{
				OutError = TEXT("The PIE world has no window to close");
				return false;
			}
			if (Window == FGlobalTabmanager::Get()->GetRootWindow())
			{
				OutError = TEXT("PIE runs inside the editor's main window, which this test must not close; it needs PIE in its own window");
				return false;
			}
			UE_LOG(LogBossFight, Log, TEXT("BFTestPIE closing PIE window title='%s'"), *Window->GetTitle().ToString());
			Window->RequestDestroyWindow();
			return true;
		}
		OutError = TEXT("No PIE world to end");
		return false;
	}
}

#endif
