#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Engine/GameEngine.h"

// Spec Q-044: the game runs at 60 fps at most (docs/PRD.md). The cap is the engine's frame rate range, so a saved user setting without a
// limit does not lift it. The editor keeps its own range, so it does not slow PIE and the automation tests.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFrameRateCapTest, "BossFight.Config.FrameRateCap",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFFrameRateCapTest::RunTest(const FString& Parameters)
{
	const UGameEngine* Game = GetDefault<UGameEngine>();
	TestTrue(TEXT("The game limits its frame rate"), Game->bSmoothFrameRate);
	TestFalse(TEXT("The game does not run at a fixed step"), Game->bUseFixedFrameRate);
	const FFloatRange& Range = Game->SmoothedFrameRateRange;
	if (TestTrue(TEXT("The game's frame rate range has an upper bound"), Range.HasUpperBound()))
	{
		TestEqual(TEXT("The game's highest frame rate"), Range.GetUpperBoundValue(), 60.f);
	}
	// A lower bound below the cap would let the limit follow the running average down after a slow scene.
	if (TestTrue(TEXT("The game's frame rate range has a lower bound"), Range.HasLowerBound()))
	{
		TestEqual(TEXT("The lowest limit"), Range.GetLowerBoundValue(), 60.f);
	}
	TestFalse(TEXT("The editor does not limit its frame rate"), GEngine->bSmoothFrameRate);
	return true;
}

#endif
