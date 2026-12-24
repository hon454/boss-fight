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

	Classifier.Press(30.0);
	Classifier.Update(30.0 + LongPressSeconds, LongPressSeconds);
	TestTrue(TEXT("Reaching the threshold becomes a long hold"), Classifier.IsLongHolding());
	TestFalse(TEXT("Releasing a long hold is not a short release"), Classifier.Release(31.0, LongPressSeconds));
	TestFalse(TEXT("The long hold ends on release"), Classifier.IsLongHolding());

	Classifier.Press(40.0);
	TestFalse(TEXT("Releasing past the threshold without an update is not a short release"), Classifier.Release(40.5, LongPressSeconds));

	return true;
}


#endif
