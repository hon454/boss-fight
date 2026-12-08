#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Combat/BFHitDetectionRules.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSweepSubdivisionCountTest, "BossFight.Attack.HitDetection.SubdivisionCount",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitWindowClipTest, "BossFight.Attack.HitDetection.HitWindowClip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSweepStepsTest, "BossFight.Attack.HitDetection.SweepSteps",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSweepArcCoverageTest, "BossFight.Attack.HitDetection.ArcCoverage",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSelectNewHitsTest, "BossFight.Attack.HitDetection.OneHitPerActor",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFHitDetectionTestData
{
	constexpr float SubdivisionDistance = 20.f;
	constexpr int32 MaxSubdivisions = 8;
	constexpr float CoverageTolerance = 0.5f;

	FBFWeaponSweepShape MakeBladeAlongX()
	{
		FBFWeaponSweepShape Shape;
		Shape.Start = FVector(17.0, 0.0, 0.0);
		Shape.End = FVector(116.0, 0.0, 0.0);
		Shape.Radius = 8.f;
		return Shape;
	}

	FTransform HalfTurnPose(float Position)
	{
		return FTransform(FRotator(0.0, 180.0 * Position, 0.0));
	}

	float DistanceToSweptCapsule(const FVector& Point, const FBFHitSweepStep& Step, const FBFWeaponSweepShape& Shape)
	{
		const FVector Axis = Step.Rotation.GetUpVector();
		const float SegmentHalf = BFHitDetectionRules::GetCapsuleHalfHeight(Shape) - Shape.Radius;
		constexpr int32 Samples = 64;
		float Best = TNumericLimits<float>::Max();
		for (int32 Index = 0; Index <= Samples; ++Index)
		{
			const FVector Center = FMath::Lerp(Step.Start, Step.End, static_cast<double>(Index) / Samples);
			const FVector Closest = FMath::ClosestPointOnSegment(Point, Center - Axis * SegmentHalf, Center + Axis * SegmentHalf);
			Best = FMath::Min(Best, static_cast<float>(FVector::Dist(Point, Closest)));
		}
		return Best;
	}

	FHitResult MakeHit(AActor* Actor, float Time)
	{
		FHitResult Hit(Actor, Actor->GetRootComponent() ? Cast<UPrimitiveComponent>(Actor->GetRootComponent()) : nullptr, FVector::ZeroVector, FVector::UpVector);
		Hit.Time = Time;
		return Hit;
	}
}

bool FBFSweepSubdivisionCountTest::RunTest(const FString& Parameters)
{
	using BFHitDetectionRules::CountSweepSubdivisions;
	using namespace BFHitDetectionTestData;

	TestEqual(TEXT("No travel is one sweep"), CountSweepSubdivisions(0.f, SubdivisionDistance, MaxSubdivisions), 1);
	TestEqual(TEXT("Travel equal to the distance is one sweep"), CountSweepSubdivisions(20.f, SubdivisionDistance, MaxSubdivisions), 1);
	TestEqual(TEXT("Travel just past the distance is two sweeps"), CountSweepSubdivisions(21.f, SubdivisionDistance, MaxSubdivisions), 2);
	TestEqual(TEXT("Travel of 70 is four sweeps"), CountSweepSubdivisions(70.f, SubdivisionDistance, MaxSubdivisions), 4);
	TestEqual(TEXT("Long travel stops at the maximum"), CountSweepSubdivisions(2000.f, SubdivisionDistance, MaxSubdivisions), MaxSubdivisions);
	TestEqual(TEXT("A zero distance uses the maximum"), CountSweepSubdivisions(50.f, 0.f, MaxSubdivisions), MaxSubdivisions);
	TestEqual(TEXT("A maximum below one still sweeps once"), CountSweepSubdivisions(50.f, SubdivisionDistance, 0), 1);
	return true;
}

bool FBFHitWindowClipTest::RunTest(const FString& Parameters)
{
	using BFHitDetectionRules::ClipToHitWindow;

	const TOptional<FFloatInterval> Inside = ClipToHitWindow(0.42f, 0.45f, 0.4f, 0.55f);
	if (TestTrue(TEXT("A frame inside the window sweeps"), Inside.IsSet()))
	{
		TestEqual(TEXT("Inside start"), Inside->Min, 0.42f);
		TestEqual(TEXT("Inside end"), Inside->Max, 0.45f);
	}

	const TOptional<FFloatInterval> Entering = ClipToHitWindow(0.3f, 0.45f, 0.4f, 0.55f);
	if (TestTrue(TEXT("A frame entering the window sweeps"), Entering.IsSet()))
	{
		TestEqual(TEXT("Entering starts at the window start"), Entering->Min, 0.4f);
		TestEqual(TEXT("Entering ends at the frame"), Entering->Max, 0.45f);
	}

	const TOptional<FFloatInterval> Spanning = ClipToHitWindow(0.3f, 0.6f, 0.4f, 0.55f);
	if (TestTrue(TEXT("A frame longer than the whole window still sweeps"), Spanning.IsSet()))
	{
		TestEqual(TEXT("Spanning starts at the window start"), Spanning->Min, 0.4f);
		TestEqual(TEXT("Spanning ends at the window end"), Spanning->Max, 0.55f);
	}

	TestFalse(TEXT("A frame before the window does not sweep"), ClipToHitWindow(0.2f, 0.35f, 0.4f, 0.55f).IsSet());
	TestFalse(TEXT("A frame after the window does not sweep"), ClipToHitWindow(0.56f, 0.6f, 0.4f, 0.55f).IsSet());
	return true;
}

bool FBFSweepStepsTest::RunTest(const FString& Parameters)
{
	using namespace BFHitDetectionTestData;
	const FBFWeaponSweepShape Shape = MakeBladeAlongX();
	const FVector Center = BFHitDetectionRules::GetShapeCenter(Shape);

	TestEqual(TEXT("Center is midway on the blade"), Center, FVector(66.5, 0.0, 0.0));
	TestEqual(TEXT("Half height covers the blade and the caps"), BFHitDetectionRules::GetCapsuleHalfHeight(Shape), 57.5f);
	TestTrue(TEXT("Capsule axis follows the blade"), BFHitDetectionRules::GetCapsuleRotation(Shape, FQuat::Identity).GetUpVector().Equals(FVector::ForwardVector, 1e-4));

	const TArray<FBFHitSweepStep> Steps = BFHitDetectionRules::MakeSweepSteps(&HalfTurnPose, FFloatInterval(0.f, 1.f), Shape, SubdivisionDistance, MaxSubdivisions);
	if (!TestEqual(TEXT("A half turn of the tip is split up to the maximum"), Steps.Num(), MaxSubdivisions))
	{
		return false;
	}
	TestTrue(TEXT("First step starts at the start pose"), Steps[0].Start.Equals(HalfTurnPose(0.f).TransformPosition(Center), 1e-3));
	TestTrue(TEXT("Last step ends at the end pose"), Steps.Last().End.Equals(HalfTurnPose(1.f).TransformPosition(Center), 1e-3));
	for (int32 Index = 1; Index < Steps.Num(); ++Index)
	{
		TestTrue(FString::Printf(TEXT("Step %d continues from the previous step"), Index), Steps[Index].Start.Equals(Steps[Index - 1].End, 1e-3));
		TestEqual(FString::Printf(TEXT("Step %d time continues"), Index), Steps[Index].StartPosition, Steps[Index - 1].EndPosition);
	}

	const TArray<FBFHitSweepStep> Still = BFHitDetectionRules::MakeSweepSteps(&HalfTurnPose, FFloatInterval(0.5f, 0.5f), Shape, SubdivisionDistance, MaxSubdivisions);
	TestEqual(TEXT("A zero length interval is one sweep"), Still.Num(), 1);
	return true;
}

bool FBFSweepArcCoverageTest::RunTest(const FString& Parameters)
{
	using namespace BFHitDetectionTestData;
	const FBFWeaponSweepShape Shape = MakeBladeAlongX();
	constexpr float FineDistance = 10.f;
	constexpr int32 FineMax = 64;

	const TArray<FBFHitSweepStep> Steps = BFHitDetectionRules::MakeSweepSteps(&HalfTurnPose, FFloatInterval(0.f, 1.f), Shape, FineDistance, FineMax);
	TestEqual(TEXT("A half turn at 10 cm is split by tip travel"), Steps.Num(), 24);

	float WorstGap = 0.f;
	for (int32 Degree = 0; Degree <= 180; ++Degree)
	{
		for (const double Radius : {17.0, 66.5, 116.0})
		{
			const FVector Point = FRotator(0.0, Degree, 0.0).RotateVector(FVector(Radius, 0.0, 0.0));
			float Best = TNumericLimits<float>::Max();
			for (const FBFHitSweepStep& Step : Steps)
			{
				Best = FMath::Min(Best, DistanceToSweptCapsule(Point, Step, Shape));
			}
			WorstGap = FMath::Max(WorstGap, Best - Shape.Radius);
		}
	}
	AddInfo(FString::Printf(TEXT("Worst arc gap outside the capsule radius: %.2f cm"), WorstGap));
	TestTrue(TEXT("Every point of the swept arc is inside a sweep"), WorstGap <= CoverageTolerance);
	return true;
}

bool FBFSelectNewHitsTest::RunTest(const FString& Parameters)
{
	using namespace BFHitDetectionTestData;
	FBFTestWorld World;
	AActor* Self = World.Spawn<AActor>();
	AActor* First = World.Spawn<AActor>();
	AActor* Second = World.Spawn<AActor>();
	AActor* AlreadyHitActor = World.Spawn<AActor>();

	const TArray<FHitResult> Hits = {
		MakeHit(First, 0.5f),
		MakeHit(Self, 0.1f),
		MakeHit(Second, 0.3f),
		MakeHit(First, 0.2f),
		MakeHit(AlreadyHitActor, 0.05f),
	};
	TSet<TObjectKey<AActor>> AlreadyHit;
	AlreadyHit.Add(AlreadyHitActor);

	const TArray<FHitResult> NewHits = BFHitDetectionRules::SelectNewHits(Hits, AlreadyHit, Self);
	if (!TestEqual(TEXT("Two new actors are hit"), NewHits.Num(), 2))
	{
		return false;
	}
	TestEqual(TEXT("Earliest new hit comes first"), NewHits[0].GetActor(), First);
	TestEqual(TEXT("An actor keeps only its earliest hit"), NewHits[0].Time, 0.2f);
	TestEqual(TEXT("The second actor follows"), NewHits[1].GetActor(), Second);

	AlreadyHit.Add(First);
	AlreadyHit.Add(Second);
	TestEqual(TEXT("Actors already hit in this window are not hit again"), BFHitDetectionRules::SelectNewHits(Hits, AlreadyHit, Self).Num(), 0);

	AlreadyHit.Reset();
	TestEqual(TEXT("A new window hits the same actors again"), BFHitDetectionRules::SelectNewHits(Hits, AlreadyHit, Self).Num(), 3);
	return true;
}

#endif
