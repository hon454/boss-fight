#pragma once

#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFGameplayCueNotify_Looping.h"
#include "Boss/BFBossProjectileDefinition.h"

namespace BFDragonFlameTest
{
	// A flame that leaves from inside the mouth: its cue and its hit spheres are placed by two assets, which must agree. A fan has one
	// flame for each line of spheres.
	inline void ExpectFlameAndHitsShareOrigin(FAutomationTestBase& Test, const TCHAR* CuePath, const TCHAR* ProjectilePath, const FGameplayTag& CueTag)
	{
		const UBFBossProjectileDefinition* Projectile = LoadObject<UBFBossProjectileDefinition>(nullptr, ProjectilePath);
		const UClass* CueClass = LoadClass<ABFGameplayCueNotify_Looping>(nullptr, CuePath);
		if (!Test.TestNotNull(TEXT("The projectile loads"), Projectile) || !Test.TestNotNull(TEXT("The cue loads"), CueClass))
		{
			return;
		}
		const ABFGameplayCueNotify_Looping* Cue = GetDefault<ABFGameplayCueNotify_Looping>(CueClass);
		Test.TestEqual(TEXT("The cue answers the flame's tag"), Cue->GameplayCueTag, CueTag);

		const FStructProperty* EffectsProperty = FindFProperty<FStructProperty>(CueClass, TEXT("LoopingEffects"));
		const FArrayProperty* ParticlesProperty = EffectsProperty ? FindFProperty<FArrayProperty>(EffectsProperty->Struct, TEXT("LoopingParticles")) : nullptr;
		if (!Test.TestNotNull(TEXT("The cue has looping particles"), ParticlesProperty))
		{
			return;
		}
		const TArray<FGameplayCueNotify_ParticleInfo>& Particles = *ParticlesProperty->ContainerPtrToValuePtr<TArray<FGameplayCueNotify_ParticleInfo>>(EffectsProperty->ContainerPtrToValuePtr<void>(Cue));
		if (!Test.TestEqual(TEXT("The cue has a flame for each line of hits"), Particles.Num(), Projectile->FanCount))
		{
			return;
		}
		Test.TestTrue(TEXT("The flame is placed from the bone"), Cue->bSetRelativeTransform);
		for (const FGameplayCueNotify_ParticleInfo& Particle : Particles)
		{
			const FGameplayCueNotify_PlacementInfo& Placement = Particle.PlacementInfoOverride;
			Test.TestTrue(TEXT("The flame has its own placement"), Particle.bOverridePlacementInfo);
			Test.TestTrue(TEXT("The flame rides the bone"), Placement.AttachPolicy == EGameplayCueNotify_AttachPolicy::AttachToTarget);
			Test.TestEqual(TEXT("The flame and the hits leave from the same bone"), Placement.SocketName, Projectile->SpawnBone);
		}

		constexpr float PlaceTolerance = 0.1f;
		constexpr double AngleTolerance = 0.1;
		Test.TestEqual(TEXT("The flame and the hits leave from the same place"), Cue->RelativeLocation, Projectile->SpawnOffset, PlaceTolerance);
		const double Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Cue->RelativeRotation.Vector().Dot(Projectile->SpawnDirection.GetSafeNormal()), -1.0, 1.0)));
		Test.TestTrue(FString::Printf(TEXT("The flame and the hits leave in the same direction (%.3f degrees apart)"), Angle), Angle <= AngleTolerance);
		if (Projectile->FanCount > 1)
		{
			Test.TestEqual(TEXT("The flames and the hits open to the same width"), Cue->FanDegrees, Projectile->FanDegrees);
			Test.TestEqual(TEXT("The flames and the hits open to the same side"), Cue->FanSide, Projectile->FanSide);
		}
		Test.TestFalse(TEXT("The hits keep that direction: not levelled"), Projectile->bLevelDirection);
		Test.TestFalse(TEXT("The hits keep that direction: not aimed at the target"), Projectile->bAimAtTarget);
		Test.TestFalse(TEXT("The hits keep that direction: not from the mouth bones"), Projectile->Mouth.IsSet());
	}
}

#endif
