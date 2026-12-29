#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFGameplayCueNotify_Looping.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystemGlobals.h"
#include "Boss/BFBossProjectileComponent.h"
#include "Boss/BFBossProjectileDefinition.h"
#include "Character/BFBossCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameplayCueManager.h"
#include "GameplayCueNotify_Burst.h"
#include "NiagaraSystem.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonFlameOriginTest, "BossFight.Dragon.FlameAndHitsShareOrigin",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonFireballLaunchCueTest, "BossFight.Dragon.FireballLaunchCueStaysAtTheMouth",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonFireballRangeEndTest, "BossFight.Dragon.FireballFadesPastItsRange",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonFlameTestData
{
	const TCHAR* const ProjectilePath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Projectile_{0}.DA_Dragon_Projectile_{0}");
	const TCHAR* const CuePath = TEXT("/Game/_BossFight/Dragon/Cues/GC_Dragon_{0}.GC_Dragon_{0}_C");

	// A flame that leaves from inside the mouth: its cue and its hit spheres are placed by two assets, which must agree. A fan has one
	// flame for each line of spheres.
	void ExpectFlameAndHitsShareOrigin(FAutomationTestBase& Test, const FString& Flame, const FGameplayTag& CueTag)
	{
		const UBFBossProjectileDefinition* Projectile = LoadObject<UBFBossProjectileDefinition>(nullptr, *FString::Format(ProjectilePath, { Flame }));
		const UClass* CueClass = LoadClass<ABFGameplayCueNotify_Looping>(nullptr, *FString::Format(CuePath, { Flame }));
		if (!Test.TestNotNull(Flame + TEXT(": the projectile loads"), Projectile) || !Test.TestNotNull(Flame + TEXT(": the cue loads"), CueClass))
		{
			return;
		}
		const ABFGameplayCueNotify_Looping* Cue = GetDefault<ABFGameplayCueNotify_Looping>(CueClass);
		Test.TestEqual(Flame + TEXT(": the cue answers the flame's tag"), Cue->GameplayCueTag, CueTag);

		const FStructProperty* EffectsProperty = FindFProperty<FStructProperty>(CueClass, TEXT("LoopingEffects"));
		const FArrayProperty* ParticlesProperty = EffectsProperty ? FindFProperty<FArrayProperty>(EffectsProperty->Struct, TEXT("LoopingParticles")) : nullptr;
		if (!Test.TestNotNull(Flame + TEXT(": the cue has looping particles"), ParticlesProperty))
		{
			return;
		}
		const TArray<FGameplayCueNotify_ParticleInfo>& Particles = *ParticlesProperty->ContainerPtrToValuePtr<TArray<FGameplayCueNotify_ParticleInfo>>(EffectsProperty->ContainerPtrToValuePtr<void>(Cue));
		if (!Test.TestEqual(Flame + TEXT(": the cue has a flame for each line of hits"), Particles.Num(), Projectile->FanCount))
		{
			return;
		}
		Test.TestTrue(Flame + TEXT(": the flame is placed from the bone"), Cue->bSetRelativeTransform);
		for (const FGameplayCueNotify_ParticleInfo& Particle : Particles)
		{
			const FGameplayCueNotify_PlacementInfo& Placement = Particle.PlacementInfoOverride;
			Test.TestTrue(Flame + TEXT(": the flame has its own placement"), Particle.bOverridePlacementInfo);
			Test.TestTrue(Flame + TEXT(": the flame rides the bone"), Placement.AttachPolicy == EGameplayCueNotify_AttachPolicy::AttachToTarget);
			Test.TestEqual(Flame + TEXT(": the flame and the hits leave from the same bone"), Placement.SocketName, Projectile->SpawnBone);
		}

		constexpr float PlaceTolerance = 0.1f;
		constexpr double AngleTolerance = 0.1;
		Test.TestEqual(Flame + TEXT(": the flame and the hits leave from the same place"), Cue->RelativeLocation, Projectile->SpawnOffset, PlaceTolerance);
		const double Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Cue->RelativeRotation.Vector().Dot(Projectile->SpawnDirection.GetSafeNormal()), -1.0, 1.0)));
		Test.TestTrue(FString::Printf(TEXT("%s: the flame and the hits leave in the same direction (%.3f degrees apart)"), *Flame, Angle), Angle <= AngleTolerance);
		if (Projectile->FanCount > 1)
		{
			Test.TestEqual(Flame + TEXT(": the flames and the hits open to the same width"), Cue->FanDegrees, Projectile->FanDegrees);
			Test.TestEqual(Flame + TEXT(": the flames and the hits open to the same side"), Cue->FanSide, Projectile->FanSide);
		}
		Test.TestFalse(Flame + TEXT(": the hits keep that direction: not levelled"), Projectile->bLevelDirection);
		Test.TestFalse(Flame + TEXT(": the hits keep that direction: not aimed at the target"), Projectile->bAimAtTarget);
		Test.TestFalse(Flame + TEXT(": the hits keep that direction: not from the mouth bones"), Projectile->Mouth.IsSet());
	}
}

bool FBFDragonFlameOriginTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonFlameTestData;

	ExpectFlameAndHitsShareOrigin(*this, TEXT("Breath"), BFGameplayTags::GameplayCue_Dragon_Breath);
	ExpectFlameAndHitsShareOrigin(*this, TEXT("FlameSweep"), BFGameplayTags::GameplayCue_Dragon_FlameSweep);
	ExpectFlameAndHitsShareOrigin(*this, TEXT("BackJumpBreath"), BFGameplayTags::GameplayCue_Dragon_BackJumpBreath);
	return true;
}

// The burst of fire at the mouth is placed by the shot and held by a bone the cue names. A cue on another bone, or on none, leaves the
// fire in the air when the head moves on.
bool FBFDragonFireballLaunchCueTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonFlameTestData;

	const UBFBossProjectileDefinition* Fireball = LoadObject<UBFBossProjectileDefinition>(nullptr, *FString::Format(ProjectilePath, { TEXT("Fireball") }));
	const UClass* CueClass = LoadClass<UGameplayCueNotify_Burst>(nullptr, *FString::Format(CuePath, { TEXT("FireballLaunch") }));
	UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C"));
	UGameplayCueManager* Manager = UAbilitySystemGlobals::Get().GetGameplayCueManager();
	if (!TestNotNull(TEXT("The fireball loads"), Fireball) || !TestNotNull(TEXT("The cue loads"), CueClass) || !TestNotNull(TEXT("The dragon loads"), DragonClass)
		|| !TestNotNull(TEXT("There is a cue manager"), Manager))
	{
		return false;
	}

	const UGameplayCueNotify_Burst* Cue = GetDefault<UGameplayCueNotify_Burst>(CueClass);
	TestEqual(TEXT("The fireball asks for the cue"), Fireball->LaunchCue, Cue->GameplayCueTag);
	const FStructProperty* EffectsProperty = FindFProperty<FStructProperty>(CueClass, TEXT("BurstEffects"));
	const FArrayProperty* ParticlesProperty = EffectsProperty ? FindFProperty<FArrayProperty>(EffectsProperty->Struct, TEXT("BurstParticles")) : nullptr;
	if (!TestNotNull(TEXT("The cue has burst particles"), ParticlesProperty))
	{
		return false;
	}
	const TArray<FGameplayCueNotify_ParticleInfo>& Particles = *ParticlesProperty->ContainerPtrToValuePtr<TArray<FGameplayCueNotify_ParticleInfo>>(EffectsProperty->ContainerPtrToValuePtr<void>(Cue));
	TestTrue(TEXT("The cue has an effect"), Particles.Num() > 0);
	for (const FGameplayCueNotify_ParticleInfo& Particle : Particles)
	{
		const FGameplayCueNotify_PlacementInfo& Placement = Particle.PlacementInfoOverride;
		TestTrue(TEXT("The fire has its own placement"), Particle.bOverridePlacementInfo);
		TestTrue(TEXT("The fire rides the bone"), Placement.AttachPolicy == EGameplayCueNotify_AttachPolicy::AttachToTarget);
		TestTrue(TEXT("The fire starts where the ball left"), Placement.AttachmentRule == EAttachmentRule::KeepWorld);
		TestEqual(TEXT("The fire rides the bone the ball leaves from"), Placement.SocketName, Fireball->SpawnBone);
	}

	FBFTestWorld World;
	ABFBossCharacter* Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass);
	UBFBossProjectileComponent* Projectiles = Dragon ? Dragon->FindComponentByClass<UBFBossProjectileComponent>() : nullptr;
	if (!TestNotNull(TEXT("The dragon can shoot"), Projectiles))
	{
		return false;
	}
	TArray<FGameplayCueParameters> Launches;
	const FDelegateHandle Handle = Manager->OnGameplayCueRouted().AddLambda(
		[&](AActor* Target, FGameplayTag Tag, EGameplayCueEvent::Type Event, const FGameplayCueParameters& CueParameters, EGameplayCueExecutionOptions)
		{
			if (Target == Dragon && Tag == Fireball->LaunchCue && Event == EGameplayCueEvent::Executed)
			{
				Launches.Add(CueParameters);
			}
		});
	Projectiles->LaunchOnce(Fireball, Dragon->GetMesh());
	UBFBossProjectileDefinition* Fan = DuplicateObject<UBFBossProjectileDefinition>(Fireball, GetTransientPackage());
	Fan->FanCount = 3;
	Fan->FanDegrees = 40.f;
	Projectiles->LaunchOnce(Fan, Dragon->GetMesh());
	Manager->OnGameplayCueRouted().Remove(Handle);

	if (TestEqual(TEXT("One burst for a ball and one for a fan of balls"), Launches.Num(), 2))
	{
		const FVector Mouth = Dragon->GetMesh()->GetSocketTransform(Fireball->SpawnBone).TransformPosition(Fireball->SpawnOffset);
		TestEqual(TEXT("The fire starts where the ball leaves"), FVector(Launches[0].Location), Mouth, 1.f);
		TestTrue(TEXT("The fire rides the dragon's mesh"), Launches[0].TargetAttachComponent.Get() == Dragon->GetMesh());
	}
	Projectiles->ClearAll();
	return true;
}

// What flies on past the range is only fire. A hit out there would come from nowhere, and a cue that stops there hangs in the air.
bool FBFDragonFireballRangeEndTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonFlameTestData;

	const UBFBossProjectileDefinition* Fireball = LoadObject<UBFBossProjectileDefinition>(nullptr, *FString::Format(ProjectilePath, { TEXT("Fireball") }));
	UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C"));
	UGameplayCueManager* Manager = UAbilitySystemGlobals::Get().GetGameplayCueManager();
	if (!TestNotNull(TEXT("The fireball loads"), Fireball) || !TestNotNull(TEXT("The dragon loads"), DragonClass) || !TestNotNull(TEXT("There is a cue manager"), Manager))
	{
		return false;
	}
	FBFTestWorld World;
	ABFBossCharacter* Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass);
	UBFBossProjectileComponent* Projectiles = Dragon ? Dragon->FindComponentByClass<UBFBossProjectileComponent>() : nullptr;
	if (!TestNotNull(TEXT("The dragon can shoot"), Projectiles))
	{
		return false;
	}
	TWeakObjectPtr<USceneComponent> Anchor;
	int32 Removals = 0;
	const FDelegateHandle Handle = Manager->OnGameplayCueRouted().AddLambda(
		[&](AActor* Target, FGameplayTag Tag, EGameplayCueEvent::Type Event, const FGameplayCueParameters& CueParameters, EGameplayCueExecutionOptions)
		{
			if (Target == Dragon && Tag == Fireball->FlightCue)
			{
				Anchor = CueParameters.TargetAttachComponent;
				Removals += Event == EGameplayCueEvent::Removed ? 1 : 0;
			}
		});
	constexpr float Frame = 1.f / 60.f;
	const auto Tick = [Projectiles](int32 Frames)
	{
		for (int32 Index = 0; Index < Frames; ++Index)
		{
			Projectiles->TickComponent(Frame, LEVELTICK_All, nullptr);
		}
	};
	Projectiles->LaunchOnce(Fireball, Dragon->GetMesh());
	Tick(FMath::CeilToInt32(Fireball->Range / Fireball->Speed / Frame) + 1);
	if (TestTrue(TEXT("The flight cue is still there past the end of the range"), Removals == 0 && Anchor.IsValid()))
	{
		const FVector End = Anchor->GetComponentLocation();
		const int32 Sweeps = Projectiles->GetRecentSweeps().Num();
		const int32 HalfFade = FMath::FloorToInt32(0.5f * Fireball->FlightFadeSeconds / Frame);
		Tick(HalfFade);
		if (TestTrue(TEXT("It is still there halfway through the fade"), Removals == 0 && Anchor.IsValid()))
		{
			TestEqual(TEXT("It flies on as fast as the ball"), FVector::Dist(End, Anchor->GetComponentLocation()), static_cast<double>(HalfFade * Frame * Fireball->Speed), 1.0);
		}
		TestEqual(TEXT("It hits nothing"), Projectiles->GetRecentSweeps().Num(), Sweeps);
		Tick(HalfFade + 1);
		TestEqual(TEXT("Then nothing is left"), Projectiles->GetLiveProjectileCount(), 0);
		TestEqual(TEXT("The cue ended once"), Removals, 1);
	}
	// Without the parameter the fire would burn on at full strength and go out at once.
	const UNiagaraSystem* Fire = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/_BossFight/Dragon/FX/NS_Dragon_Fireball.NS_Dragon_Fireball"));
	if (TestNotNull(TEXT("The fire loads"), Fire))
	{
		const FNiagaraVariable Fade(FNiagaraTypeDefinition::GetFloatDef(), UBFBossProjectileComponent::FlightFadeParameter);
		TestNotNull(TEXT("The fire fades by the parameter the component sets"), Fire->GetExposedParameters().GetParameterData(Fade));
	}
	Manager->OnGameplayCueRouted().Remove(Handle);
	Projectiles->ClearAll();
	return true;
}

#endif
