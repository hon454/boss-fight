#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAnimNotify_GameplayCue.h"
#include "AbilitySystem/BFAnimNotifyState_HitWindow.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Combat/BFBoneSweepRules.h"
#include "Combat/BFHitSweepComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayCueNotify_Burst.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"
#include "Sound/SoundBase.h"
#include "Tests/BFTestCues.h"
#include "Tests/BFTestDummies.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonClawSlamPressTest, "BossFight.Dragon.ClawSlam.PressHitsAroundThePaw",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonClawSlamCueTest, "BossFight.Dragon.ClawSlam.CuesShowTheStrikes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonClawSlamTestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const PlayerClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	const TCHAR* const PressDustPath = TEXT("/Game/_BossFight/Dragon/FX/Slam/NS_Dragon_ClawSlamPressDust.NS_Dragon_ClawSlamPressDust");
	const TCHAR* const CuePaths[] = { TEXT("/Game/_BossFight/Dragon/Cues/GC_Dragon_ClawSlam.GC_Dragon_ClawSlam_C"), TEXT("/Game/_BossFight/Dragon/Cues/GC_Dragon_ClawSlamPress.GC_Dragon_ClawSlamPress_C") };
	constexpr float TickSeconds = 1.f / 60.f;
	// Past the end of the second strike.
	constexpr float StopAt = 4.f;
	constexpr float DownTolerance = 5.f;
	// A paw that still falls at the cue is on the ground by then.
	constexpr int32 RestTicks = 6;
	// Q-083: the sound of a strike starts within 0.05 s of the landing.
	constexpr float MaxCueDelay = 0.05f;

	struct FSide
	{
		const TCHAR* AttackPath;
		// 1 for the dragon's right.
		float Right;
	};
	const FSide Sides[] = { { TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_RightClawSlam.DA_Dragon_Attack_RightClawSlam"), 1.f },
		{ TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_LeftClawSlam.DA_Dragon_Attack_LeftClawSlam"), -1.f } };

	struct FPlace
	{
		const TCHAR* Name;
		// Ahead of the dragon's root and to the side of the paw that strikes.
		FVector2D Place;
		int32 FirstHits;
		int32 PressHits;
	};
}

bool FBFDragonClawSlamPressTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonClawSlamTestData;

	UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
	for (const FSide& Side : Sides)
	{
		const UBFBossAttackDefinition* Asset = LoadObject<UBFBossAttackDefinition>(nullptr, Side.AttackPath);
		if (!TestNotNull(TEXT("The dragon loads"), DragonClass) || !TestNotNull(TEXT("The slam loads"), Asset))
		{
			return false;
		}
		// The paw lands 8.9 m ahead and 0.8 m to its side.
		const FPlace Places[] = {
			{ TEXT("at the paw"), FVector2D(895.f, 80.f), 1, 1 },
			{ TEXT("3 m past the paw"), FVector2D(1195.f, 80.f), 0, 1 },
			{ TEXT("4 m past the paw"), FVector2D(1295.f, 80.f), 0, 0 },
			{ TEXT("beside the chest"), FVector2D(300.f, 350.f), 0, 0 },
			{ TEXT("beside the belly"), FVector2D(0.f, 350.f), 0, 0 },
			{ TEXT("beside the chest on the other side"), FVector2D(300.f, -350.f), 0, 0 } };
		UBFBossAttackDefinition* Planted = DuplicateObject<UBFBossAttackDefinition>(Asset, GetTransientPackage());
		Planted->TrackingRate = 0.f;

		FBFTestWorld World;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ABFTrainingDummy* Target = World.Spawn<ABFTrainingDummy>();
		ABFBossCharacter* Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform::Identity, Params);
		const UBFHitSweepComponent* HitSweep = Dragon ? Dragon->FindComponentByClass<UBFHitSweepComponent>() : nullptr;
		if (!TestNotNull(TEXT("The target spawns"), Target) || !TestNotNull(TEXT("The dragon has a hit sweep"), HitSweep))
		{
			return false;
		}
		Target->GetCharacterMovement()->GravityScale = 0.f;
		Target->SetActorLocation(FVector(5000.f, 0.f, 0.f));
		Dragon->GetCharacterMovement()->GravityScale = 0.f;
		const float Floor = Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		TBFTestDummies<> Dummies;
		for (const FPlace& Place : Places)
		{
			Dummies.Add(World, FVector(Place.Place.X, Place.Place.Y * Side.Right, Floor));
		}
		const int32 BaseSerial = HitSweep->GetHitWindowSerial();
		TestTrue(TEXT("The slam starts"), Dragon->GetCombat()->StartAttack(Target, Planted));
		int32 Hits[2][UE_ARRAY_COUNT(Places)] = {};
		const FName Paw = BFBoneSweepRules::SelectWindowShapes(Planted->Shapes, Planted->WindowShapes, 1).Last().Bone;
		TArray<float> PawHeights;
		const uint64 FirstFrame = GFrameCounter + 1;
		const BFTestCues::FRecorder Cues(*Dragon);
		for (float Seconds = 0.f; Seconds < StopAt; Seconds += TickSeconds)
		{
			Dummies.HoldPlaces();
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, TickSeconds);
			PawHeights.Add(Dragon->GetMesh()->GetSocketLocation(Paw).Z);
			const int32 Window = HitSweep->GetHitWindowSerial() - BaseSerial - 1;
			Dummies.ReadHits([&Hits, Window](int32 Index)
			{
				if (Window == 0 || Window == 1)
				{
					++Hits[Window][Index];
				}
			});
		}
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Places); ++Index)
		{
			TestEqual(FString::Printf(TEXT("%s: hits of the first strike %s"), *Asset->GetName(), Places[Index].Name), Hits[0][Index], Places[Index].FirstHits);
			TestEqual(FString::Printf(TEXT("%s: hits of the second strike %s"), *Asset->GetName(), Places[Index].Name), Hits[1][Index], Places[Index].PressHits);
		}
		for (const FGameplayTag& Tag : { FGameplayTag(BFGameplayTags::GameplayCue_Dragon_ClawSlam), FGameplayTag(BFGameplayTags::GameplayCue_Dragon_ClawSlamPress) })
		{
			const FString What = Asset->GetName() + TEXT(" ") + Tag.ToString();
			const TArray<BFTestCues::FRecorder::FCue> Strikes = Cues.Find(Tag);
			if (!TestEqual(What + TEXT(": cues"), Strikes.Num(), 1))
			{
				continue;
			}
			const int32 CueTick = static_cast<int32>(Strikes[0].Frame - FirstFrame);
			const int32 LaterTick = CueTick + RestTicks;
			if (!TestTrue(What + TEXT(": the paw is watched past the cue"), PawHeights.IsValidIndex(CueTick) && PawHeights.IsValidIndex(LaterTick)))
			{
				continue;
			}
			TestNearlyEqual(What + TEXT(": the paw is down at the cue"), PawHeights[CueTick], PawHeights[LaterTick], DownTolerance);
			int32 DownTick = CueTick;
			while (DownTick > 0 && FMath::Abs(PawHeights[DownTick - 1] - PawHeights[CueTick]) < DownTolerance)
			{
				--DownTick;
			}
			// The paw comes down between the tick before DownTick and DownTick.
			const float LongestDelay = (CueTick - DownTick + 1) * TickSeconds;
			TestTrue(FString::Printf(TEXT("%s: %.3f s at most from the paw to the cue"), *What, LongestDelay), LongestDelay <= MaxCueDelay + UE_KINDA_SMALL_NUMBER);
		}
	}
	return true;
}

bool FBFDragonClawSlamCueTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonClawSlamTestData;

	const UNiagaraSystem* Dust = LoadObject<UNiagaraSystem>(nullptr, PressDustPath);
	const UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, PlayerClassPath);
	if (!TestNotNull(TEXT("The dust loads"), Dust) || !TestNotNull(TEXT("The player's class loads"), PlayerClass))
	{
		return false;
	}
	const uint8* Data = Dust->GetExposedParameters().GetParameterData(FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), TEXT("User.Radius")));
	if (!TestNotNull(TEXT("The dust has a radius"), Data))
	{
		return false;
	}
	float DustRadius = 0.f;
	FMemory::Memcpy(&DustRadius, Data, sizeof(DustRadius));
	const float PlayerRadius = PlayerClass->GetDefaultObject<ABFPlayerCharacter>()->GetCapsuleComponent()->GetScaledCapsuleRadius();

	TArray<const USoundBase*> StrikeSounds;
	for (const TCHAR* const CuePath : CuePaths)
	{
		const UClass* CueClass = LoadClass<UGameplayCueNotify_Burst>(nullptr, CuePath);
		if (!TestNotNull(FString::Printf(TEXT("%s loads"), CuePath), CueClass))
		{
			return false;
		}
		const TArray<const USoundBase*> Sounds = BFTestCues::ReadSounds(*FindFProperty<FStructProperty>(CueClass, TEXT("BurstEffects"))->ContainerPtrToValuePtr<FGameplayCueNotify_BurstEffects>(CueClass->GetDefaultObject()));
		TestEqual(FString::Printf(TEXT("%s sounds of the strike and of the stones that it throws"), CuePath), Sounds.Num(), 2);
		for (const USoundBase* const Sound : Sounds)
		{
			if (TestNotNull(FString::Printf(TEXT("A sound of %s loads"), CuePath), Sound))
			{
				TestNotNull(FString::Printf(TEXT("%s fades with the distance"), *Sound->GetName()), Sound->AttenuationSettings.Get());
				StrikeSounds.AddUnique(Sound);
			}
		}
	}
	TestEqual(TEXT("Each strike has its own two sounds"), StrikeSounds.Num(), 4);

	const FGameplayTag Tags[] = { BFGameplayTags::GameplayCue_Dragon_ClawSlam, BFGameplayTags::GameplayCue_Dragon_ClawSlamPress };
	for (const FSide& Side : Sides)
	{
		const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, Side.AttackPath);
		if (!TestNotNull(TEXT("The slam loads"), Attack) || !TestNotNull(TEXT("The slam has a montage"), Attack->Montage.Get()))
		{
			return false;
		}
		TArray<FFloatInterval> Windows;
		for (const FAnimNotifyEvent& Notify : Attack->Montage->Notifies)
		{
			if (Notify.NotifyStateClass && Notify.NotifyStateClass->IsA<UBFAnimNotifyState_HitWindow>())
			{
				Windows.Emplace(Notify.GetTriggerTime(), Notify.GetEndTriggerTime());
			}
		}
		Windows.Sort([](const FFloatInterval& A, const FFloatInterval& B) { return A.Min < B.Min; });
		if (!TestEqual(FString::Printf(TEXT("%s strikes"), *Attack->GetName()), Windows.Num(), 2))
		{
			return false;
		}
		for (int32 Strike = 0; Strike < 2; ++Strike)
		{
			const FString What = FString::Printf(TEXT("%s, strike %d"), *Attack->GetName(), Strike + 1);
			const TConstArrayView<FBFBoneSweepShape> Shapes = BFBoneSweepRules::SelectWindowShapes(Attack->Shapes, Attack->WindowShapes, Strike);
			if (!TestTrue(What + TEXT(" has shapes"), Shapes.Num() > 0))
			{
				return false;
			}
			// The paw is the last shape of both strikes, and the only one of the second.
			const FBFBoneSweepShape& Paw = Shapes.Last();
			int32 Cues = 0;
			for (const FAnimNotifyEvent& Notify : Attack->Montage->Notifies)
			{
				const UBFAnimNotify_GameplayCue* Cue = Cast<UBFAnimNotify_GameplayCue>(Notify.Notify);
				if (Cue && Cue->CueTag == Tags[Strike])
				{
					++Cues;
					TestTrue(What + TEXT(": the cue is in its hit window"), Windows[Strike].Contains(Notify.GetTriggerTime()));
					TestEqual(What + TEXT(": the cue is under the paw that hits"), Cue->FloorBone, Paw.Bone);
				}
			}
			TestEqual(What + TEXT(": cues"), Cues, 1);
			if (Strike == 1)
			{
				TestEqual(What + TEXT(": the dust fills the ground it hits"), DustRadius, Paw.Radius + PlayerRadius, 0.1f);
			}
		}
	}
	return true;
}

#endif
