#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Input/BFPressDurationClassifier.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPressDurationShortReleaseTest, "BossFight.MovementAndCamera.PressDuration.ShortRelease",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFPressDurationShortReleaseTest::RunTest(const FString& Parameters)
{
	constexpr double LongPressSeconds = 0.3;
	FBFPressDurationClassifier Classifier;

	TestFalse(TEXT("Release without a press is not a short release"), Classifier.Release(0.0, LongPressSeconds));

	Classifier.Press(10.0);
	Classifier.Update(10.1, LongPressSeconds);
	TestTrue(TEXT("Pressed before the threshold"), Classifier.IsPressed());
	TestFalse(TEXT("Not long holding before the threshold"), Classifier.IsLongHolding());
	TestTrue(TEXT("Releasing before the threshold is a short release"), Classifier.Release(10.2, LongPressSeconds));
	TestFalse(TEXT("Released"), Classifier.IsPressed());
	TestFalse(TEXT("A second release does not repeat the short release"), Classifier.Release(10.25, LongPressSeconds));

	Classifier.Press(20.0);
	TestTrue(TEXT("Releasing without any update in between is still classified by elapsed time"), Classifier.Release(20.1, LongPressSeconds));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPressDurationLongHoldTest, "BossFight.MovementAndCamera.PressDuration.LongHold",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFPressDurationLongHoldTest::RunTest(const FString& Parameters)
{
	constexpr double LongPressSeconds = 0.25;
	FBFPressDurationClassifier Classifier;

	Classifier.Press(5.0);
	Classifier.Update(5.24, LongPressSeconds);
	TestFalse(TEXT("Just under the threshold is not a long hold"), Classifier.IsLongHolding());
	Classifier.Update(5.25, LongPressSeconds);
	TestTrue(TEXT("Reaching the threshold becomes a long hold"), Classifier.IsLongHolding());
	Classifier.Update(6.0, LongPressSeconds);
	TestTrue(TEXT("The long hold continues while pressed"), Classifier.IsLongHolding());
	TestFalse(TEXT("Releasing a long hold is not a short release"), Classifier.Release(6.1, LongPressSeconds));
	TestFalse(TEXT("The long hold ends on release"), Classifier.IsLongHolding());

	Classifier.Press(7.0);
	TestFalse(TEXT("Releasing past the threshold without an update is not a short release"), Classifier.Release(7.5, LongPressSeconds));

	Classifier.Press(8.0);
	TestFalse(TEXT("A new press starts without a long hold"), Classifier.IsLongHolding());
	TestTrue(TEXT("A new short press after a long hold is a short release"), Classifier.Release(8.1, LongPressSeconds));

	return true;
}

#endif
