#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Boss/BFBossMouth.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossMouthGapTest, "BossFight.Dragon.Mouth.Gap",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossMouthGapTest::RunTest(const FString& Parameters)
{
	using namespace BFBossMouthRules;

	const FVector Upper = FVector(1.f, 0.f, 0.f);
	TestTrue(TEXT("A closed mouth points along the upper jaw"), GapDirection(Upper, FQuat::Identity).Equals(Upper, 1.e-4f));

	// The lower jaw drops 46 degrees, as the dragon's does when the fireball leaves (impl-1, 2026-12-17).
	const FQuat Drop(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(46.f));
	const FVector Lower = Drop.RotateVector(Upper);
	const FVector Gap = GapDirection(Upper * 300.f, Drop);
	const auto Degrees = [](const FVector& A, const FVector& B) { return FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(A, B))); };
	TestEqual(TEXT("The gap is half the opening from the upper jaw"), Degrees(Gap, Upper), 23.0, 1.e-2);
	TestEqual(TEXT("The gap is half the opening from the lower jaw"), Degrees(Gap, Lower), 23.0, 1.e-2);
	TestTrue(TEXT("The gap leans the way the lower jaw opens"), Gap.Z < 0.f);
	TestTrue(TEXT("The gap is a unit vector"), FMath::IsNearlyEqual(Gap.Size(), 1.f, 1.e-4f));
	TestTrue(TEXT("Lean 1 points along the lower jaw"), GapDirection(Upper, Drop, 1.f).Equals(Lower, 1.e-4f));
	TestTrue(TEXT("Lean 0 points along the upper jaw"), GapDirection(Upper, Drop, 0.f).Equals(Upper, 1.e-4f));
	TestEqual(TEXT("Lean 0.25 is a quarter of the opening"), Degrees(GapDirection(Upper, Drop, 0.25f), Upper), 11.5, 1.e-2);
	return true;
}

#endif
