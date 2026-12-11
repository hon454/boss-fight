#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Footstep/BFFootstepRules.h"
#include "Footstep/BFFootstepSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFootstepFindCellTest, "BossFight.Footstep.Rules.FindCell",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFootstepPickVariantTest, "BossFight.Footstep.Rules.PickVariant",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFootstepNoRepeatTest, "BossFight.Footstep.Rules.NoRepeatOver50Steps",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFootstepAcceptStepTest, "BossFight.Footstep.Rules.AcceptStep",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFootstepVolumePitchTest, "BossFight.Footstep.Rules.VolumeAndPitch",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFFootstepRulesTestData
{
	constexpr EPhysicalSurface Stone = SurfaceType1;
	constexpr EPhysicalSurface Dirt = SurfaceType2;
	constexpr EPhysicalSurface Unlisted = SurfaceType3;

	FBFFootstepCell MakeCell(EPhysicalSurface Surface, EBFFootstepStrength Strength)
	{
		FBFFootstepCell Cell;
		Cell.Surface = Surface;
		Cell.Strength = Strength;
		return Cell;
	}
}

bool FBFFootstepFindCellTest::RunTest(const FString& Parameters)
{
	using namespace BFFootstepRulesTestData;
	using BFFootstepRules::FindCellIndex;

	const TArray<FBFFootstepCell> Cells = {
		MakeCell(SurfaceType_Default, EBFFootstepStrength::Light),
		MakeCell(SurfaceType_Default, EBFFootstepStrength::Heavy),
		MakeCell(Stone, EBFFootstepStrength::Heavy),
		MakeCell(Dirt, EBFFootstepStrength::Light),
	};
	TestEqual(TEXT("Exact surface and strength"), FindCellIndex(Cells, Stone, EBFFootstepStrength::Heavy), 2);
	TestEqual(TEXT("Exact dirt cell"), FindCellIndex(Cells, Dirt, EBFFootstepStrength::Light), 3);
	TestEqual(TEXT("Missing surface falls back to default of the same strength"), FindCellIndex(Cells, Stone, EBFFootstepStrength::Light), 0);
	TestEqual(TEXT("Unlisted surface falls back to default"), FindCellIndex(Cells, Unlisted, EBFFootstepStrength::Heavy), 1);
	TestEqual(TEXT("Default surface finds its own cell"), FindCellIndex(Cells, SurfaceType_Default, EBFFootstepStrength::Light), 0);
	TestEqual(TEXT("No cell of that strength"), FindCellIndex(Cells, Stone, EBFFootstepStrength::Medium), INDEX_NONE);

	TArray<FBFFootstepArmorCell> ArmorCells;
	ArmorCells.AddDefaulted(2);
	ArmorCells[0].Strength = EBFFootstepStrength::Light;
	ArmorCells[1].Strength = EBFFootstepStrength::Heavy;
	TestEqual(TEXT("Armor cell by strength"), BFFootstepRules::FindArmorCellIndex(ArmorCells, EBFFootstepStrength::Heavy), 1);
	TestEqual(TEXT("Missing armor cell"), BFFootstepRules::FindArmorCellIndex(ArmorCells, EBFFootstepStrength::Medium), INDEX_NONE);
	return true;
}

bool FBFFootstepPickVariantTest::RunTest(const FString& Parameters)
{
	using BFFootstepRules::PickVariant;

	TestEqual(TEXT("No variants"), PickVariant(0, INDEX_NONE, 0.5f), INDEX_NONE);
	TestEqual(TEXT("One variant repeats"), PickVariant(1, 0, 0.9f), 0);
	TestEqual(TEXT("First pick low"), PickVariant(4, INDEX_NONE, 0.f), 0);
	TestEqual(TEXT("First pick high"), PickVariant(4, INDEX_NONE, 1.f), 3);
	TestEqual(TEXT("Skips previous at the bottom"), PickVariant(4, 0, 0.f), 1);
	TestEqual(TEXT("Skips previous in the middle"), PickVariant(4, 1, 0.4f), 2);
	TestEqual(TEXT("Below previous stays"), PickVariant(4, 2, 0.2f), 0);
	TestEqual(TEXT("Top random never wraps"), PickVariant(4, 3, 1.f), 2);
	TestEqual(TEXT("Invalid previous is ignored"), PickVariant(4, 7, 0.f), 0);
	return true;
}

bool FBFFootstepNoRepeatTest::RunTest(const FString& Parameters)
{
	FRandomStream Random(20261211);
	for (int32 Count = 2; Count <= 6; ++Count)
	{
		TArray<int32> Hits;
		Hits.SetNumZeroed(Count);
		int32 Previous = INDEX_NONE;
		for (int32 Step = 0; Step < 50; ++Step)
		{
			const int32 Pick = BFFootstepRules::PickVariant(Count, Previous, Random.FRand());
			if (!TestTrue(FString::Printf(TEXT("Count %d step %d in range"), Count, Step), Pick >= 0 && Pick < Count))
			{
				return false;
			}
			TestNotEqual(FString::Printf(TEXT("Count %d step %d differs from previous"), Count, Step), Pick, Previous);
			++Hits[Pick];
			Previous = Pick;
		}
		for (int32 Variant = 0; Variant < Count; ++Variant)
		{
			TestTrue(FString::Printf(TEXT("Count %d variant %d is used"), Count, Variant), Hits[Variant] > 0);
		}
	}
	return true;
}

bool FBFFootstepAcceptStepTest::RunTest(const FString& Parameters)
{
	using BFFootstepRules::ShouldAcceptStep;

	TestTrue(TEXT("First step"), ShouldAcceptStep(-1.0, 0.0, 0.15f));
	TestFalse(TEXT("Inside the interval"), ShouldAcceptStep(1.0, 1.1, 0.15f));
	TestTrue(TEXT("At the interval"), ShouldAcceptStep(1.0, 1.15, 0.15f));
	TestTrue(TEXT("After the interval"), ShouldAcceptStep(1.0, 1.5, 0.15f));
	return true;
}

bool FBFFootstepVolumePitchTest::RunTest(const FString& Parameters)
{
	using namespace BFFootstepRules;

	TestEqual(TEXT("Volume low edge"), PickVolumeDb(-6.f, 2.f, 0.f), -8.f);
	TestEqual(TEXT("Volume middle"), PickVolumeDb(-6.f, 2.f, 0.5f), -6.f);
	TestEqual(TEXT("Volume high edge"), PickVolumeDb(-6.f, 2.f, 1.f), -4.f);
	TestEqual(TEXT("Volume clamps random"), PickVolumeDb(0.f, 2.f, 3.f), 2.f);
	TestEqual(TEXT("Pitch low edge"), PickPitch(0.05f, 0.f), 0.95f, KINDA_SMALL_NUMBER);
	TestEqual(TEXT("Pitch high edge"), PickPitch(0.05f, 1.f), 1.05f, KINDA_SMALL_NUMBER);
	TestEqual(TEXT("0 dB is unity gain"), DbToGain(0.f), 1.f, KINDA_SMALL_NUMBER);
	TestEqual(TEXT("-6 dB gain"), DbToGain(-6.f), 0.501187f, 1.e-4f);
	TestEqual(TEXT("Unity pitch is 0 semitones"), PitchToSemitones(1.f), 0.f, KINDA_SMALL_NUMBER);
	TestEqual(TEXT("Double pitch is 12 semitones"), PitchToSemitones(2.f), 12.f, 1.e-4f);
	TestEqual(TEXT("Pitch 1.05"), PitchToSemitones(1.05f), 0.844652f, 1.e-4f);
	return true;
}

#endif
