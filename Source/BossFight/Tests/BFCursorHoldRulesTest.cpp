#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Input/BFCursorHoldRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCursorHoldRulesTest, "BossFight.Input.CursorHoldRules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFCursorHoldRulesTest
{
	FBFCursorHoldState MakeHeld()
	{
		FBFCursorHoldState State;
		State.bGameTakesInput = true;
		State.bWindowInFront = true;
		State.bCaptured = true;
		State.bClipped = true;
		State.bWasHeld = true;
		return State;
	}
}

// Q-074: the cursor left the window in the middle of a fight, and nothing took it back.
bool FBFCursorHoldRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFCursorHoldRulesTest;
	const FBFCursorHoldState Held = MakeHeld();
	TestEqual(TEXT("Held, nothing is done again"), BFCursorHoldRules::FindAction(Held), EBFCursorHoldAction::None);

	FBFCursorHoldState Loosened = Held;
	Loosened.bClipped = false;
	TestEqual(TEXT("The clip gone, the cursor is clipped again"), BFCursorHoldRules::FindAction(Loosened), EBFCursorHoldAction::Clip);

	FBFCursorHoldState TitleBar = Loosened;
	TitleBar.bCaptured = false;
	TitleBar.bWasHeld = false;
	TestEqual(TEXT("Back by the title bar, the capture is taken without a click"), BFCursorHoldRules::FindAction(TitleBar), EBFCursorHoldAction::Capture);

	FBFCursorHoldState Behind = TitleBar;
	Behind.bWindowInFront = false;
	Behind.bWasHeld = true;
	TestEqual(TEXT("Behind another window, the cursor is left alone"), BFCursorHoldRules::FindAction(Behind), EBFCursorHoldAction::None);
	Behind.bClipped = true;
	TestEqual(TEXT("Behind another window, that window's clip is left alone"), BFCursorHoldRules::FindAction(Behind), EBFCursorHoldAction::None);

	FBFCursorHoldState Menu = TitleBar;
	Menu.bGameTakesInput = false;
	TestEqual(TEXT("In a menu, the cursor is free"), BFCursorHoldRules::FindAction(Menu), EBFCursorHoldAction::None);
	Menu.bClipped = true;
	Menu.bWasHeld = true;
	TestEqual(TEXT("A menu opened and the game's clip stayed, the clip is let go"), BFCursorHoldRules::FindAction(Menu), EBFCursorHoldAction::Release);
	Menu.bWasHeld = false;
	TestEqual(TEXT("It is let go once"), BFCursorHoldRules::FindAction(Menu), EBFCursorHoldAction::None);

	const FIntRect Window(700, 200, 1980, 920);
	TestTrue(TEXT("A clip to the window holds the cursor"), BFCursorHoldRules::IsClippedTo(Window, Window));
	TestTrue(TEXT("A clip rounded inward holds it"), BFCursorHoldRules::IsClippedTo(FIntRect(701, 201, 1979, 919), Window));
	TestFalse(TEXT("The whole desktop does not"), BFCursorHoldRules::IsClippedTo(FIntRect(0, 0, 2560, 1440), Window));
	TestFalse(TEXT("A clip open on one side does not"), BFCursorHoldRules::IsClippedTo(FIntRect(700, 200, 2560, 920), Window));
	return true;
}

#endif
