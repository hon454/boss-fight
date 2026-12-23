#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Boss/BFBossProjectileRules.h"
#include "Tests/BFTestLoopingCue.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLoopingCueRemovalTest, "BossFight.Intro.CueParticlesEndAtOnce",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLoopingCueFanTest, "BossFight.Dragon.CueFan",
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

bool FBFLoopingCueFanTest::RunTest(const FString& Parameters)
{
	FBFTestWorld World;
	const FVector Place(60.0, -15.0, 0.0);
	const FRotator Middle(0.f, 10.f, 25.f);
	const FVector Side = FVector::UpVector;
	constexpr float Degrees = 40.f;
	for (const int32 Count : { 1, 7 })
	{
		ABFTestLoopingCue* Cue = World.Spawn<ABFTestLoopingCue>();
		AActor* Target = World.Spawn<AActor>();
		if (!TestNotNull(TEXT("The cue spawns"), Cue) || !TestNotNull(TEXT("The target spawns"), Target))
		{
			return false;
		}
		Cue->bSetRelativeTransform = true;
		Cue->RelativeLocation = Place;
		Cue->RelativeRotation = Middle;
		Cue->FanDegrees = Degrees;
		Cue->FanSide = Side;
		TArray<UBFTestFXComponent*> Effects;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Effects.Add(NewObject<UBFTestFXComponent>(Target));
			Cue->GetParticles().Add(Effects.Last());
		}
		Cue->Begin(*Target);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector Wanted = BFBossProjectileRules::FanDirection(Middle.Vector(), Side, Degrees, Index, Count);
			TestTrue(FString::Printf(TEXT("Effect %d of %d points along its line of the fan"), Index, Count), Effects[Index]->GetRelativeRotation().Vector().Equals(Wanted, 1.e-3));
			TestTrue(FString::Printf(TEXT("Effect %d of %d leaves from the cue's place"), Index, Count), Effects[Index]->GetRelativeLocation().Equals(Place, 1.e-3));
		}
		TestTrue(FString::Printf(TEXT("The middle effect of %d keeps the cue's rotation"), Count), Effects[Count / 2]->GetRelativeRotation().Equals(Middle, 1.e-2));
		Cue->End(*Target);
	}
	return true;
}

#endif
