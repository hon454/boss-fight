#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Combat/BFBoneSweepRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBoneSweepShapesTest, "BossFight.Attack.BoneSweep.Shapes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBoneSweepShapesTest::RunTest(const FString& Parameters)
{
	using namespace BFBoneSweepRules;

	const FBFBoneSweepSegment Capsule{ FVector(0.f, 0.f, 0.f), FVector(200.f, 0.f, 0.f) };
	TestEqual(TEXT("Capsule center is the midpoint"), GetCenter(Capsule), FVector(100.f, 0.f, 0.f));
	TestEqual(TEXT("Capsule half height covers the segment and the radius"), GetHalfHeight(Capsule, 30.f), 130.f);
	TestTrue(TEXT("Capsule axis follows the segment"), GetRotation(Capsule).GetUpVector().Equals(FVector::ForwardVector, 1.e-4f));

	const FBFBoneSweepSegment Sphere{ FVector(10.f, 20.f, 30.f), FVector(10.f, 20.f, 30.f) };
	TestEqual(TEXT("Sphere half height equals the radius"), GetHalfHeight(Sphere, 40.f), 40.f);
	TestTrue(TEXT("Sphere rotation is identity"), GetRotation(Sphere).Equals(FQuat::Identity));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBoneSweepStepsTest, "BossFight.Attack.BoneSweep.Steps",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBoneSweepStepsTest::RunTest(const FString& Parameters)
{
	using namespace BFBoneSweepRules;

	const auto ArcAt = [](float Position)
	{
		const float Angle = FMath::DegreesToRadians(180.f * Position);
		const FVector Tip(FMath::Cos(Angle) * 1000.f, FMath::Sin(Angle) * 1000.f, 0.f);
		TArray<FBFBoneSweepSegment> Segments;
		Segments.Add({ Tip * 0.5f, Tip });
		Segments.Add({ Tip * 0.2f, Tip * 0.2f });
		return Segments;
	};
	const TArray<float> Radii{ 50.f, 80.f };
	const TArray<FBFBoneSweepStep> Steps = MakeSweepSteps(ArcAt, FFloatInterval(0.f, 1.f), Radii, 100.f, 64);

	TestEqual(TEXT("The chord of 2000 cm splits into 20 sub steps for both shapes"), Steps.Num(), 40);
	TestEqual(TEXT("Steps alternate between shapes"), Steps[1].ShapeIndex, 1);
	TestEqual(TEXT("The first step starts at the window start"), Steps[0].StartPosition, 0.f);
	TestEqual(TEXT("The last step ends at the window end"), Steps.Last().EndPosition, 1.f);
	TestEqual(TEXT("Each shape keeps its radius"), Steps[1].Radius, 80.f);
	float MaxCenterGap = 0.f;
	for (int32 Index = 2; Index < Steps.Num(); ++Index)
	{
		TestEqual(TEXT("Steps of a shape are continuous"), Steps[Index].Start, Steps[Index - 2].End);
		MaxCenterGap = FMath::Max(MaxCenterGap, static_cast<float>(FVector::Dist(Steps[Index].Start, Steps[Index].End)));
	}
	TestTrue(TEXT("Sub steps follow the arc closely"), MaxCenterGap < 125.f);

	const TArray<FBFBoneSweepStep> Capped = MakeSweepSteps(ArcAt, FFloatInterval(0.f, 1.f), Radii, 1.f, 4);
	TestEqual(TEXT("The subdivision cap holds"), Capped.Num(), 8);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBoneSweepWindowShapesTest, "BossFight.Attack.BoneSweep.WindowShapes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBoneSweepWindowShapesTest::RunTest(const FString& Parameters)
{
	using namespace BFBoneSweepRules;

	FBFBoneSweepShape Claw;
	Claw.Bone = TEXT("hand_r");
	FBFBoneSweepShape Jaw;
	Jaw.Bone = TEXT("Jaw");
	FBFBoneSweepShape Tail;
	Tail.Bone = TEXT("tail_03");
	const TArray<FBFBoneSweepShape> Default{ Tail };
	FBFBoneSweepShapeList ClawWindow;
	ClawWindow.Shapes = { Claw };
	FBFBoneSweepShapeList JawWindow;
	JawWindow.Shapes = { Jaw };
	const TArray<FBFBoneSweepShapeList> PerWindow{ ClawWindow, JawWindow, FBFBoneSweepShapeList() };

	TestEqual(TEXT("The first window sweeps only its own list"), SelectWindowShapes(Default, PerWindow, 0)[0].Bone, FName(TEXT("hand_r")));
	TestEqual(TEXT("The second window sweeps only its own list"), SelectWindowShapes(Default, PerWindow, 1)[0].Bone, FName(TEXT("Jaw")));
	TestEqual(TEXT("The second window sweeps one shape"), SelectWindowShapes(Default, PerWindow, 1).Num(), 1);
	TestEqual(TEXT("An empty list falls back to the attack's shapes"), SelectWindowShapes(Default, PerWindow, 2)[0].Bone, FName(TEXT("tail_03")));
	TestEqual(TEXT("A window past the lists falls back to the attack's shapes"), SelectWindowShapes(Default, PerWindow, 5)[0].Bone, FName(TEXT("tail_03")));
	TestEqual(TEXT("No lists keep the attack's shapes"), SelectWindowShapes(Default, {}, 0)[0].Bone, FName(TEXT("tail_03")));
	return true;
}

#endif
