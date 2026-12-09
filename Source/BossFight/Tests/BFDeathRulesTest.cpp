#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Character/BFDeathRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDeathRestSecondsTest, "BossFight.Death.Rules.RestSeconds",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDeathSequenceTest, "BossFight.Death.Rules.Sequence",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDeathSequenceNeverCutsDissolveTest, "BossFight.Death.Rules.RespawnNeverCutsDissolve",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDeathRulesTestData
{
	constexpr float Tolerance = 0.0001f;

	struct FValues
	{
		const TCHAR* Name;
		float RestMontagePosition;
		float PlayRate;
		float Lie;
		float Dissolve;
		float Wait;
	};

	const FValues Sets[] = {
		{ TEXT("start values"), 1.75f, 0.65f, 0.8f, 2.0f, 0.5f },
		{ TEXT("full speed, short dissolve"), 1.75f, 1.0f, 0.3f, 0.6f, 0.0f },
		{ TEXT("slow motion, long dissolve"), 1.75f, 0.4f, 1.5f, 4.0f, 1.0f },
	};
}

bool FBFDeathRestSecondsTest::RunTest(const FString& Parameters)
{
	using namespace BFDeathRulesTestData;
	using BFDeathRules::GetRestSeconds;

	TestEqual(TEXT("At 0.65x the body rests at 1.75 / 0.65 s"), GetRestSeconds(1.75f, 0.65f), 1.75f / 0.65f, Tolerance);
	TestEqual(TEXT("At 1x the rest time is the montage position"), GetRestSeconds(1.75f, 1.f), 1.75f, Tolerance);
	TestEqual(TEXT("At 2x the body rests twice as early"), GetRestSeconds(1.75f, 2.f), 0.875f, Tolerance);
	TestEqual(TEXT("A zero play rate falls back to the montage position"), GetRestSeconds(1.75f, 0.f), 1.75f, Tolerance);
	TestEqual(TEXT("A negative position clamps to 0"), GetRestSeconds(-1.f, 0.65f), 0.f, Tolerance);
	return true;
}

bool FBFDeathSequenceTest::RunTest(const FString& Parameters)
{
	using namespace BFDeathRulesTestData;
	using BFDeathRules::MakeDeathSequence;

	const FBFDeathSequence Start = MakeDeathSequence(1.75f / 0.65f, 0.8f, 2.0f, 0.5f);
	TestEqual(TEXT("Start values: rest"), Start.RestSeconds, 2.6923f, 0.001f);
	TestEqual(TEXT("Start values: the dissolve starts after lying 0.8 s"), Start.DissolveStartSeconds, 3.4923f, 0.001f);
	TestEqual(TEXT("Start values: the dissolve ends 2.0 s later"), Start.DissolveEndSeconds, 5.4923f, 0.001f);
	TestEqual(TEXT("Start values: respawn comes 0.5 s after the dissolve"), Start.RespawnSeconds, 5.9923f, 0.001f);

	const FBFDeathSequence Instant = MakeDeathSequence(0.f, 0.f, 0.f, 0.f);
	TestEqual(TEXT("All zero: respawn at rest"), Instant.RespawnSeconds, 0.f, Tolerance);

	const FBFDeathSequence Negative = MakeDeathSequence(1.f, -1.f, -2.f, -3.f);
	TestEqual(TEXT("Negative durations count as 0: dissolve start"), Negative.DissolveStartSeconds, 1.f, Tolerance);
	TestEqual(TEXT("Negative durations count as 0: respawn"), Negative.RespawnSeconds, 1.f, Tolerance);
	return true;
}

bool FBFDeathSequenceNeverCutsDissolveTest::RunTest(const FString& Parameters)
{
	using namespace BFDeathRulesTestData;

	for (const FValues& Values : Sets)
	{
		const float Rest = BFDeathRules::GetRestSeconds(Values.RestMontagePosition, Values.PlayRate);
		const FBFDeathSequence Sequence = BFDeathRules::MakeDeathSequence(Rest, Values.Lie, Values.Dissolve, Values.Wait);
		const float Sum = Rest + Values.Lie + Values.Dissolve + Values.Wait;
		TestEqual(FString::Printf(TEXT("%s: respawn is the sum of the four values"), Values.Name), Sequence.RespawnSeconds, Sum, Tolerance);
		TestTrue(FString::Printf(TEXT("%s: the dissolve starts after the body rests"), Values.Name), Sequence.DissolveStartSeconds >= Sequence.RestSeconds);
		TestEqual(FString::Printf(TEXT("%s: the dissolve runs its full length"), Values.Name), Sequence.DissolveEndSeconds - Sequence.DissolveStartSeconds, Values.Dissolve, Tolerance);
		TestTrue(FString::Printf(TEXT("%s: respawn does not cut the dissolve"), Values.Name), Sequence.RespawnSeconds >= Sequence.DissolveEndSeconds);
	}
	return true;
}

#endif
