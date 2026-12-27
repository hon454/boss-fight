#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "BFCameraViews.h"

// The view farther back is compared as one that keeps the size of the player. A wrong distance would only look like another taste.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCameraViewsTest, "BossFight.Tuning.CameraViews", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFCameraViewsTest::RunTest(const FString& Parameters)
{
	const FBFCameraViewValues Original = { 90.0, -550.0 };
	const auto GetSize = [](const FBFCameraViewValues& Values) { return 1.0 / (FMath::Abs(Values.BoomX) * FMath::Tan(FMath::DegreesToRadians(Values.FieldOfView * 0.5))); };

	const FBFCameraViewValues Same = BFCameraViewRules::GetValues(EBFCameraView::Original, Original);
	TestTrue(TEXT("The original view is what the rig has"), Same.FieldOfView == Original.FieldOfView && Same.BoomX == Original.BoomX);
	const FBFCameraViewValues Narrow = BFCameraViewRules::GetValues(EBFCameraView::Narrow, Original);
	TestTrue(TEXT("The narrow view keeps the distance"), Narrow.BoomX == Original.BoomX);
	const FBFCameraViewValues Back = BFCameraViewRules::GetValues(EBFCameraView::NarrowBack, Original);
	TestTrue(TEXT("The view farther back is as narrow, on the same side of the player"), Back.FieldOfView == Narrow.FieldOfView && Back.BoomX < Original.BoomX);
	TestNearlyEqual(TEXT("The player keeps the size in it"), GetSize(Back) / GetSize(Original), 1.0, 1e-9);
	return true;
}

#endif
