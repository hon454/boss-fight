#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "UI/BFHUDVisibilityRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHUDHideReasonsTest, "BossFight.UI.HUD.HideReasons",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFHUDHideReasonsTest::RunTest(const FString& Parameters)
{
	const EBFHUDHideReason All[] = { EBFHUDHideReason::Pause, EBFHUDHideReason::Result, EBFHUDHideReason::Intro };

	FBFHUDHideReasons One;
	TestFalse(TEXT("The HUD shows with no reason"), One.IsHidden());
	TestFalse(TEXT("Taking away a reason that is not there changes nothing"), One.Set(EBFHUDHideReason::Pause, false));
	TestTrue(TEXT("The first reason hides the HUD"), One.Set(EBFHUDHideReason::Pause, true));
	TestFalse(TEXT("The same reason again changes nothing"), One.Set(EBFHUDHideReason::Pause, true));
	TestTrue(TEXT("The reason is there"), One.Has(EBFHUDHideReason::Pause));
	TestFalse(TEXT("Another reason is not there"), One.Has(EBFHUDHideReason::Result) || One.Has(EBFHUDHideReason::Intro));
	TestTrue(TEXT("The last reason shows the HUD as it goes"), One.Set(EBFHUDHideReason::Pause, false));

	// Every order in which three reasons can go.
	for (int32 First = 0; First < 3; ++First)
	{
		for (int32 Step = 1; Step <= 2; ++Step)
		{
			const EBFHUDHideReason Order[] = { All[First], All[(First + Step) % 3], All[(First + 2 * Step) % 3] };
			const FString Case = FString::Printf(TEXT("Reasons go %d, %d, %d"), static_cast<int32>(Order[0]), static_cast<int32>(Order[1]), static_cast<int32>(Order[2]));
			FBFHUDHideReasons Reasons;
			for (const EBFHUDHideReason Reason : All)
			{
				Reasons.Set(Reason, true);
			}
			TestFalse(Case + TEXT(": the first leaves the HUD hidden"), Reasons.Set(Order[0], false));
			TestFalse(Case + TEXT(": the second leaves the HUD hidden"), Reasons.Set(Order[1], false));
			TestTrue(Case + TEXT(": hidden until the last"), Reasons.IsHidden());
			TestTrue(Case + TEXT(": the last shows the HUD"), Reasons.Set(Order[2], false));
			TestFalse(Case + TEXT(": the HUD shows"), Reasons.IsHidden());
		}
	}
	return true;
}

#endif
