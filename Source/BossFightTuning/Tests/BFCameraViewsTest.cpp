#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "BFCameraViews.h"

// A value that is not found or not put back would only look like another taste.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCameraViewsTest, "BossFight.Tuning.CameraViews", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFCameraViewsTest::RunTest(const FString& Parameters)
{
	TArray<FBFTuningEntry> Entries;
	for (const TCHAR* Path : { TEXT("/Game/_BossFight/Player/Camera/CR_Free.CR_Free"), TEXT("/Game/_BossFight/Player/Camera/CR_LockOn.CR_LockOn") })
	{
		UObject* Rig = LoadObject<UObject>(nullptr, Path);
		if (!TestNotNull(Path, Rig))
		{
			return false;
		}
		ForEachObjectWithOuter(Rig, [&Entries](UObject* Node) { BFTuningCatalog::AddRigValues(*Node, Entries); });
	}

	FBFTuningSession Session;
	FBFCameraViews Views;
	Views.SetEntries(Entries);
	const auto Show = [&Session, &Views](EBFCameraView View)
	{
		Views.Choose(Session, View);
		Views.Tick(Session, 10.f);
		return Views.GetChosen(Session) == View;
	};
	const auto Read = [&Entries](const TCHAR* Rig, const TCHAR* Property)
	{
		const FBFTuningEntry* Entry = Entries.FindByPredicate([Rig, Property](const FBFTuningEntry& Candidate) { return Candidate.GetAssetName() == Rig && Candidate.Property == Property; });
		FBFTuningValue Value;
		return Entry && Entry->Read(Value) ? TOptional<double>(Value.Get()) : TOptional<double>();
	};
	const auto ReadRig = [&Read](const TCHAR* Rig)
	{
		return FBFCameraViewValues{ Read(Rig, TEXT("FieldOfView.Value")).Get(0.0), Read(Rig, TEXT("BoomOffset.Value.X")).Get(0.0), Read(Rig, TEXT("BoomOffset.Value.Z")).Get(0.0),
			Read(Rig, TEXT("IdealFramingLocation.Value.Y")) };
	};
	const auto IsNear = [](const FBFCameraViewValues& A, const FBFCameraViewValues& B)
	{
		return FMath::IsNearlyEqual(A.FieldOfView, B.FieldOfView, 1e-3) && FMath::IsNearlyEqual(A.BoomX, B.BoomX, 1e-3) && FMath::IsNearlyEqual(A.BoomZ, B.BoomZ, 1e-3)
			&& A.FramingY.IsSet() == B.FramingY.IsSet() && FMath::IsNearlyEqual(A.FramingY.Get(0.0), B.FramingY.Get(0.0), 1e-3);
	};
	const FBFCameraViewValues Free = ReadRig(TEXT("CR_Free"));
	const FBFCameraViewValues LockOn = ReadRig(TEXT("CR_LockOn"));
	TestTrue(TEXT("Only the lock-on rig frames a point"), !Free.FramingY.IsSet() && LockOn.FramingY.IsSet());

	TestTrue(TEXT("The saved rigs are the original view"), Views.GetChosen(Session) == EBFCameraView::Original);
	for (const EBFCameraView View : { EBFCameraView::Before75, EBFCameraView::Before90 })
	{
		TestTrue(TEXT("The view is shown"), Show(View));
		TestTrue(TEXT("The free rig has every number of the view"), IsNear(ReadRig(TEXT("CR_Free")), BFCameraViewRules::GetValues(View, Free)));
		TestTrue(TEXT("The lock-on rig has every number of the view"), IsNear(ReadRig(TEXT("CR_LockOn")), BFCameraViewRules::GetValues(View, LockOn)));
	}
	TestTrue(TEXT("The original view is shown again"), Show(EBFCameraView::Original));
	TestTrue(TEXT("It is exactly the saved one"), Session.GetChanges().IsEmpty());
	return true;
}

#endif
