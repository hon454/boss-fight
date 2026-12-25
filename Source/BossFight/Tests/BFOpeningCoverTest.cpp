#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "UI/BFOpeningCoverWidget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFOpeningCoverTest, "BossFight.UI.OpeningCover", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFOpeningCoverTest::RunTest(const FString& Parameters)
{
	constexpr float FrameSeconds = 1.f / 60.f;
	FBFResultBannerTiming Timing;
	Timing.HoldSeconds = 0.1f;
	Timing.FadeOutSeconds = 0.6f;
	UBFOpeningCoverWidget* Cover = NewObject<UBFOpeningCoverWidget>();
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
	return true;
}

#endif
