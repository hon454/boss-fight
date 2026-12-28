#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"

// Spec Q-127: the game does not tear. Only this section of the engine's settings wins over the bUseVSync=False that every PC saved before.
// PIE has its own variable. It stays off, so captures and measurements in PIE do not wait for the display.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFVSyncTest, "BossFight.Config.VSync",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFVSyncTest::RunTest(const FString& Parameters)
{
	int32 Game = 0;
	TestTrue(TEXT("The game's system settings set the vertical sync"), GConfig->GetInt(TEXT("SystemSettings"), TEXT("r.VSync"), Game, GEngineIni));
	TestEqual(TEXT("The game's vertical sync"), Game, 1);
	const IConsoleVariable* Editor = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSyncEditor"));
	if (TestNotNull(TEXT("The variable of the editor's vertical sync"), Editor))
	{
		TestEqual(TEXT("The editor's vertical sync"), Editor->GetInt(), 0);
	}
	return true;
}

#endif
