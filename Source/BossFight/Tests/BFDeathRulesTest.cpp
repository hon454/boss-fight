#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Character/BFDeathRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDeathSequenceTest, "BossFight.Death.Rules.Sequence",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDeathRulesTestData
{
	constexpr float Tolerance = 0.0001f;
}

bool FBFDeathSequenceTest::RunTest(const FString& Parameters)
{
	using namespace BFDeathRulesTestData;
	using BFDeathRules::GetRestSeconds;
	using BFDeathRules::MakeDeathSequence;

	TestEqual(TEXT("A slower montage rests later"), GetRestSeconds(1.75f, 0.65f), 2.6923f, 0.001f);
	TestEqual(TEXT("A zero play rate falls back to the montage position"), GetRestSeconds(1.75f, 0.f), 1.75f, Tolerance);
	TestEqual(TEXT("A negative position clamps to 0"), GetRestSeconds(-1.f, 0.65f), 0.f, Tolerance);

	const FBFDeathSequence Start = MakeDeathSequence(2.7f, 0.8f, 2.f);
	TestEqual(TEXT("The body rests at the rest time"), Start.RestSeconds, 2.7f, Tolerance);
	TestEqual(TEXT("The dissolve starts after the body has lain there"), Start.DissolveStartSeconds, 3.5f, Tolerance);
	TestEqual(TEXT("The dissolve runs its full length"), Start.DissolveEndSeconds, 5.5f, Tolerance);

	const FBFDeathSequence Instant = MakeDeathSequence(0.f, 0.f, 0.f);
	TestEqual(TEXT("All zero: the dissolve ends at rest"), Instant.DissolveEndSeconds, 0.f, Tolerance);

	const FBFDeathSequence Negative = MakeDeathSequence(1.f, -1.f, -2.f);
	TestEqual(TEXT("Negative durations count as 0: dissolve start"), Negative.DissolveStartSeconds, 1.f, Tolerance);
	TestEqual(TEXT("Negative durations count as 0: dissolve end"), Negative.DissolveEndSeconds, 1.f, Tolerance);
	return true;
}

#endif
