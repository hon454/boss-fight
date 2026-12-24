#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFGameplayCueNotify_Looping.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Boss/BFBossProjectileDefinition.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonFlameOriginTest, "BossFight.Dragon.FlameAndHitsShareOrigin",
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

#endif
