#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Tests/BFTestLoopingCue.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLoopingCueRemovalTest, "BossFight.Intro.CueParticlesEndAtOnce",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLoopingCueRemovalTest::RunTest(const FString& Parameters)
{
	FBFTestWorld World;
	for (const bool bAtOnce : { true, false })
	{
		ABFTestLoopingCue* Cue = World.Spawn<ABFTestLoopingCue>();
		AActor* Target = World.Spawn<AActor>();
		if (!TestNotNull(TEXT("The cue spawns"), Cue) || !TestNotNull(TEXT("The target spawns"), Target))
		{
			return false;
		}
		Cue->bParticlesEndAtOnce = bAtOnce;
		Cue->Begin(*Target);
		UBFTestFXComponent* Particles = NewObject<UBFTestFXComponent>(Target);
		Cue->GetParticles().Add(Particles);
		Cue->End(*Target);
		TestEqual(FString::Printf(TEXT("The particles end at once (asked: %d)"), bAtOnce), Particles->bEndedAtOnce, bAtOnce);
		TestEqual(TEXT("The cue lets go of its particles"), Cue->GetParticles().Num(), 0);
	}
	return true;
}

#endif
