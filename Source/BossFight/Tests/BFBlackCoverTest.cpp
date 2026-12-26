#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "UI/BFBlackCoverRules.h"
#include "UI/BFBlackCoverWidget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBlackCoverTest, "BossFight.UI.BlackCover", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBlackCoverRulesTest, "BossFight.UI.BlackCoverRules", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBlackCoverTest::RunTest(const FString& Parameters)
{
	constexpr float FrameSeconds = 1.f / 60.f;
	FBFResultBannerTiming Timing;
	Timing.HoldSeconds = 0.1f;
	Timing.FadeOutSeconds = 0.6f;
	UBFBlackCoverWidget* Cover = NewObject<UBFBlackCoverWidget>();
	const auto AdvanceFor = [Cover, FrameSeconds](float Seconds)
	{
		for (float Elapsed = 0.f; Elapsed < Seconds; Elapsed += FrameSeconds)
		{
			Cover->Advance(FrameSeconds);
		}
	};

	Cover->Cover(Timing);
	TestEqual(TEXT("Black at once"), Cover->GetRenderOpacity(), 1.f);
	TestTrue(TEXT("The cover takes no pointer"), Cover->GetVisibility() == ESlateVisibility::HitTestInvisible);
	Cover->Advance(5.f);
	Cover->Advance(5.f);
	TestEqual(TEXT("Still black after the long frames of a map load"), Cover->GetRenderOpacity(), 1.f);

	AdvanceFor(0.3f);
	const float Darkness = Cover->GetRenderOpacity();
	TestTrue(FString::Printf(TEXT("Clearing (%.3f)"), Darkness), Darkness > 0.f && Darkness < 1.f);
	Cover->SetHeld(true);
	AdvanceFor(1.f);
	TestEqual(TEXT("Held, it stays as dark as it is"), Cover->GetRenderOpacity(), Darkness);
	Cover->SetHeld(false);

	Cover->Cover(Timing);
	TestEqual(TEXT("A retry in the middle of the opening is black again"), Cover->GetRenderOpacity(), 1.f);
	AdvanceFor(0.8f);
	TestEqual(TEXT("Clear at the end"), Cover->GetRenderOpacity(), 0.f);
	TestTrue(TEXT("Nothing of the cover is left at the end"), Cover->GetVisibility() == ESlateVisibility::Collapsed);

	Cover->Cover(Timing);
	AdvanceFor(0.4f);
	const float FromDarkness = Cover->GetRenderOpacity();
	Cover->Close(0.6f);
	TestEqual(TEXT("A close in the middle of the opening goes on from its darkness"), Cover->GetRenderOpacity(), FromDarkness);
	AdvanceFor(1.f);
	TestEqual(TEXT("The opening clears nothing any more"), Cover->GetRenderOpacity(), FromDarkness);
	Cover->SetClosingElapsed(0.3);
	TestTrue(FString::Printf(TEXT("Closing (%.3f from %.3f)"), Cover->GetRenderOpacity(), FromDarkness), Cover->GetRenderOpacity() > FromDarkness && Cover->GetRenderOpacity() < 1.f);
	Cover->SetClosingElapsed(0.6);
	TestEqual(TEXT("Black at the end of the close"), Cover->GetRenderOpacity(), 1.f);
	TestTrue(TEXT("The closed cover takes no pointer"), Cover->GetVisibility() == ESlateVisibility::HitTestInvisible);
	return true;
}

bool FBFBlackCoverRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFBlackCoverRules;
	TestEqual(TEXT("The close starts from the darkness there is"), GetClosingDarkness(0.4f, 0.6f, 0.0), 0.4f);
	TestEqual(TEXT("Half the time, half the way to black"), GetClosingDarkness(0.4f, 0.6f, 0.3), 0.7f, UE_KINDA_SMALL_NUMBER);
	TestEqual(TEXT("From black it stays black"), GetClosingDarkness(1.f, 0.6f, 0.3), 1.f);
	TestEqual(TEXT("A long frame does not go past black"), GetClosingDarkness(0.f, 0.6f, 5.0), 1.f);
	TestEqual(TEXT("No time, black at once"), GetClosingDarkness(0.f, 0.f, 0.0), 1.f);

	TestFalse(TEXT("No map before black, however long it takes"), CanOpenMap(0.99f, 0.1, 5.0));
	TestFalse(TEXT("From a black screen the confirm sound still gets its time"), CanOpenMap(1.f, 0.1, 0.05));
	TestTrue(TEXT("Black and the sound started: the map opens"), CanOpenMap(1.f, 0.1, 0.1));
	return true;
}

#endif
