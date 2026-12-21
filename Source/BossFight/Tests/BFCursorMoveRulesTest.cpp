#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Input/BFCursorMoveRules.h"

#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCursorMoveRulesTest, "BossFight.Input.CursorMoveRules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

// Q-027: the switch from the mouse to the pad turned the camera 128 degrees, in PIE and in the packaged game. The move CommonInput sends
// with the switch starts where Slate's new stand-in cursor starts, about 2^31 pixels away.
bool FBFCursorMoveRulesTest::RunTest(const FString& Parameters)
{
	const float Lowest = static_cast<float>(std::numeric_limits<int32>::min());
	// The switch's move in the packaged game: from the new stand-in cursor to the focused widget at (2560, 1024).
	const FVector2f Switch = FVector2f(2560.f, 1024.f) - FVector2f(Lowest, Lowest);
	// The same move to a widget on a screen left of and above the main one.
	const FVector2f SwitchLeftScreen = FVector2f(-7680.f, -4320.f) - FVector2f(Lowest, Lowest);

	TestTrue(TEXT("The switch's move is beyond any mouse"), BFCursorMoveRules::IsBeyondAnyMouse(Switch));
	TestTrue(TEXT("The switch's move to a screen left of the main one is beyond any mouse"), BFCursorMoveRules::IsBeyondAnyMouse(SwitchLeftScreen));
	TestTrue(TEXT("Beyond any mouse on one axis is beyond any mouse"), BFCursorMoveRules::IsBeyondAnyMouse(FVector2f(3.f, -Switch.Y)));
	TestFalse(TEXT("A mouse step of a few pixels is a mouse's"), BFCursorMoveRules::IsBeyondAnyMouse(FVector2f(40.f, -3.f)));
	TestFalse(TEXT("A fast flick is a mouse's"), BFCursorMoveRules::IsBeyondAnyMouse(FVector2f(-4000.f, 1500.f)));
	TestFalse(TEXT("A jump across a desktop of many screens is a mouse's"), BFCursorMoveRules::IsBeyondAnyMouse(FVector2f(30720.f, 8640.f)));
	TestFalse(TEXT("No move is a mouse's"), BFCursorMoveRules::IsBeyondAnyMouse(FVector2f::ZeroVector));

	TestTrue(TEXT("Captured, the switch's move is dropped"), BFCursorMoveRules::ShouldDrop(true, Switch));
	TestFalse(TEXT("Not captured, the switch's move only places the cursor"), BFCursorMoveRules::ShouldDrop(false, Switch));
	TestFalse(TEXT("Captured, a mouse step goes to the camera"), BFCursorMoveRules::ShouldDrop(true, FVector2f(40.f, -3.f)));
	TestFalse(TEXT("Captured, a fast flick goes to the camera"), BFCursorMoveRules::ShouldDrop(true, FVector2f(-4000.f, 1500.f)));
	return true;
}

#endif
