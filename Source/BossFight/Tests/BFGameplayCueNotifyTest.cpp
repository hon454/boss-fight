#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Boss/BFBossProjectileRules.h"
#include "Tests/BFTestLoopingCue.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLoopingCueRemovalTest, "BossFight.Intro.CueParticlesEndAtOnce",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLoopingCueFanTest, "BossFight.Dragon.CueFan",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLoopingCueStartTest, "BossFight.Dragon.CueStartsWhereTheTargetWas",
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

bool FBFLoopingCueStartTest::RunTest(const FString& Parameters)
{
	FBFTestWorld World;
	// The target looks along +Y. It moves along its facing, back, and to its side.
	const FRotator Facing(0.f, 90.f, 0.f);
	for (const TPair<FVector, float>& Case : { TPair<FVector, float>(FVector(0.0, 6000.0, 0.0), -120.f), TPair<FVector, float>(FVector(0.0, -6000.0, 0.0), 120.f),
		TPair<FVector, float>(FVector(6000.0, 0.0, 0.0), 0.f) })
	{
		for (const FName Name : { FName(TEXT("Ahead")), FName() })
		{
			ABFTestLoopingCue* Cue = World.Spawn<ABFTestLoopingCue>();
			AActor* Target = World.Spawn<AActor>();
			if (!TestNotNull(TEXT("The cue spawns"), Cue) || !TestNotNull(TEXT("The target spawns"), Target))
			{
				return false;
			}
			USceneComponent* Root = NewObject<USceneComponent>(Target);
			Target->SetRootComponent(Root);
			Root->SetWorldRotation(Facing);
			Root->ComponentVelocity = Case.Key;
			UBFTestFXComponent* Effect = NewObject<UBFTestFXComponent>(Target);
			Cue->GetParticles().Add(Effect);
			Cue->StartAheadParameter = Name;
			FGameplayCueParameters CueParameters;
			CueParameters.RawMagnitude = 0.02f;
			Cue->Begin(*Target, CueParameters);
			if (Name.IsNone())
			{
				TestEqual(TEXT("A cue without the parameter leaves the effect as it is"), Effect->Floats.Num(), 0);
				continue;
			}
			const float* Ahead = Effect->Floats.Find(TEXT("User.Ahead"));
			TestTrue(FString::Printf(TEXT("A target that moves %s was %.0f cm ahead (%.1f)"), *Case.Key.ToCompactString(), Case.Value, Ahead ? *Ahead : UE_BIG_NUMBER),
				Ahead && FMath::IsNearlyEqual(*Ahead, Case.Value, 0.1f));
		}
	}
	return true;
}

#endif
