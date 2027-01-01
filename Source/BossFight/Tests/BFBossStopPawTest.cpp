#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Algo/Count.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "Boss/BFBossLocomotionSettings.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Tests/BFTestCues.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossStopPawLandsTest, "BossFight.Dragon.StopPaw.EveryPawInTheAirIsHeardOnceAsItLands",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossStopPawNextMoveTest, "BossFight.Dragon.StopPaw.TheNextMoveEndsIt",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFBossStopPawTestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const ClawSwipePath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_RightClawSwipe.DA_Dragon_Attack_RightClawSwipe");
	constexpr float TickSeconds = 1.f / 60.f;

	struct FStopScene
	{
		FBFTestWorld World;
		ABFBossCharacter* Dragon = nullptr;
		ABFTrainingDummy* Target = nullptr;
		UBFBossLocomotionComponent* Locomotion = nullptr;
		const UBFBossLocomotionSettings* Settings = nullptr;
		TUniquePtr<BFTestCues::FRecorder> Cues;
		TArray<float> StandingHeights;

		bool Spawn(FAutomationTestBase& Test)
		{
			UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Dragon = DragonClass ? World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform::Identity, Params) : nullptr;
			Target = World.Get()->SpawnActor<ABFTrainingDummy>(ABFTrainingDummy::StaticClass(), FTransform(FVector(20000.f, 0.f, 0.f)), Params);
			Locomotion = Dragon ? Dragon->GetLocomotion() : nullptr;
			Settings = Locomotion ? Locomotion->GetSettings() : nullptr;
			if (!Test.TestTrue(TEXT("The dragon, its target and its locomotion settings are there"), Target && Settings && Settings->WalkMontage) || !World.StandOnFloor(*Dragon))
			{
				return false;
			}
			Dragon->GetCharacterMovement()->GravityScale = 0.f;
			Cues = MakeUnique<BFTestCues::FRecorder>(*Dragon);
			constexpr float SettleSeconds = 0.5f;
			for (float Seconds = 0.f; Seconds < SettleSeconds; Seconds += TickSeconds)
			{
				Tick();
			}
			for (const FBFBossPaw& Paw : Settings->Paws)
			{
				StandingHeights.Add(GetToeHeight(Paw));
			}
			return true;
		}

		void Tick()
		{
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, TickSeconds);
		}

		void TickWalk()
		{
			constexpr float StopDistance = 100.f;
			Locomotion->MoveToward(Target, StopDistance);
			Tick();
		}

		void WalkTo(float Seconds)
		{
			for (int32 Frame = FMath::RoundToInt(Seconds / TickSeconds); Frame > 0; --Frame)
			{
				TickWalk();
			}
		}

		float GetToeHeight(const FBFBossPaw& Paw) const
		{
			const USkeletalMeshComponent* Mesh = Dragon->GetMesh();
			double Lowest = UE_BIG_NUMBER;
			for (const FName Toe : Paw.ToeBones)
			{
				Lowest = FMath::Min(Lowest, Mesh->GetSocketLocation(Toe).Z - Mesh->GetComponentLocation().Z);
			}
			return static_cast<float>(Lowest);
		}

		TArray<BFTestCues::FRecorder::FCue> Steps() const { return Cues->Find(BFGameplayTags::GameplayCue_Dragon_Footfall_Light); }
	};
}

// Walks one round and a part of the next, stops, and compares the steps that are heard of each paw with the times at which its toes come down to where
// they stood before the walk.
bool FBFBossStopPawLandsTest::RunTest(const FString& Parameters)
{
	using namespace BFBossStopPawTestData;

	constexpr int32 StopTimes = 48;
	constexpr float MaxDelaySeconds = 0.05f;
	int32 LandedAfterStop = 0;
	int32 StoppedWithAStepDue = 0;
	float WorstDelay = 0.f;
	for (int32 Stop = 0; Stop < StopTimes; ++Stop)
	{
		FStopScene Scene;
		if (!Scene.Spawn(*this))
		{
			return false;
		}
		const int32 NumPaws = Scene.Settings->Paws.Num();
		TArray<bool> InTheAir;
		InTheAir.Init(false, NumPaws);
		TArray<TArray<uint64>> Landings;
		Landings.SetNum(NumPaws);
		TArray<TArray<uint64>> Heard;
		Heard.SetNum(NumPaws);
		int32 Seen = 0;
		const auto Watch = [&]()
		{
			const USkeletalMeshComponent* Mesh = Scene.Dragon->GetMesh();
			const TArray<BFTestCues::FRecorder::FCue> Steps = Scene.Steps();
			for (; Seen < Steps.Num(); ++Seen)
			{
				int32 Nearest = 0;
				const auto DistanceTo = [&](int32 Paw) { return FVector::Dist2D(Mesh->GetSocketLocation(Scene.Settings->Paws[Paw].FloorBone), Steps[Seen].Parameters.Location); };
				for (int32 Paw = 1; Paw < NumPaws; ++Paw)
				{
					Nearest = DistanceTo(Paw) < DistanceTo(Nearest) ? Paw : Nearest;
				}
				Heard[Nearest].Add(GFrameCounter);
			}
			for (int32 Paw = 0; Paw < NumPaws; ++Paw)
			{
				const float Rise = Scene.GetToeHeight(Scene.Settings->Paws[Paw]) - Scene.StandingHeights[Paw];
				if (Rise >= Scene.Settings->PawStepRise)
				{
					InTheAir[Paw] = true;
				}
				else if (Rise <= Scene.Settings->PawContactGap && InTheAir[Paw])
				{
					InTheAir[Paw] = false;
					Landings[Paw].Add(GFrameCounter);
				}
			}
		};
		const float Round = Scene.Settings->WalkMontage->GetPlayLength();
		const int32 WalkFrames = FMath::RoundToInt(Round * (1.f + static_cast<float>(Stop) / StopTimes) / TickSeconds);
		// The first step out of the stand hardly leaves the floor.
		constexpr float FirstStepSeconds = 0.5f;
		Scene.WalkTo(FirstStepSeconds);
		Seen = Scene.Steps().Num();
		for (int32 Frame = FMath::RoundToInt(FirstStepSeconds / TickSeconds); Frame < WalkFrames; ++Frame)
		{
			Scene.TickWalk();
			Watch();
		}
		const float StopPosition = Scene.Dragon->GetMesh()->GetAnimInstance()->Montage_GetPosition(Scene.Settings->WalkMontage);
		const uint64 StopFrame = GFrameCounter;
		Scene.Locomotion->StopMoving();
		constexpr float AfterSeconds = 0.3f;
		for (float Seconds = 0.f; Seconds < Scene.Settings->WalkBlendOut + AfterSeconds; Seconds += TickSeconds)
		{
			Scene.Tick();
			Watch();
		}
		for (int32 Paw = 0; Paw < NumPaws; ++Paw)
		{
			const FString Name = FString::Printf(TEXT("Stopped at %.3f s of the walk, %s"), StopPosition, *Scene.Settings->Paws[Paw].FloorBone.ToString());
			if (!TestEqual(Name + TEXT(": each landing is heard once"), Heard[Paw].Num(), Landings[Paw].Num()) || Heard[Paw].IsEmpty() || Heard[Paw].Last() <= StopFrame)
			{
				continue;
			}
			const float Delay = (static_cast<float>(Heard[Paw].Last()) - static_cast<float>(Landings[Paw].Last())) * TickSeconds;
			if (Landings[Paw].Last() <= StopFrame)
			{
				++StoppedWithAStepDue;
				TestEqual(Name + TEXT(": a step that the walk no longer plays is heard at once"), Heard[Paw].Last(), StopFrame + 1);
				continue;
			}
			++LandedAfterStop;
			WorstDelay = FMath::Max(WorstDelay, FMath::Abs(Delay));
			TestTrue(FString::Printf(TEXT("%s: it is heard as the paw lands (%.3f s after)"), *Name, Delay), FMath::Abs(Delay) <= MaxDelaySeconds + UE_KINDA_SMALL_NUMBER);
		}
	}
	AddInfo(FString::Printf(TEXT("%d stops: %d paws landed after the stop, at most %.3f s from their sound. %d were down with their step still due."), StopTimes, LandedAfterStop, WorstDelay,
		StoppedWithAStepDue));
	TestTrue(TEXT("The stops cover paws in the air and paws that are down before the walk plays their step"), LandedAfterStop > 0 && StoppedWithAStepDue > 0);
	return true;
}

bool FBFBossStopPawNextMoveTest::RunTest(const FString& Parameters)
{
	using namespace BFBossStopPawTestData;

	struct FCase
	{
		const TCHAR* Name;
		TFunction<void(FStopScene&)> Start;
	};
	const UBFBossAttackDefinition* ClawSwipe = LoadObject<UBFBossAttackDefinition>(nullptr, ClawSwipePath);
	if (!TestNotNull(TEXT("The attack loads"), ClawSwipe))
	{
		return false;
	}
	const FCase Cases[] = {
		{ TEXT("Nothing"), [](FStopScene&) {} },
		{ TEXT("An attack"), [this, ClawSwipe](FStopScene& Scene) { TestTrue(TEXT("The attack starts"), Scene.Dragon->FindComponentByClass<UBFBossCombatComponent>()->StartAttack(Scene.Target, ClawSwipe)); } },
		{ TEXT("A turn"), [this](FStopScene& Scene)
			{
				Scene.Target->SetActorLocation(Scene.Dragon->GetActorLocation() + FVector(0.f, 5000.f, 0.f));
				TestTrue(TEXT("The turn starts"), Scene.Locomotion->TurnToward(Scene.Target) == EBFBossMoveResult::Turning);
			} },
		{ TEXT("Death"), [](FStopScene& Scene) { Scene.Dragon->GetAbilitySystemComponent()->AddLooseGameplayTag(BFGameplayTags::State_Dead); } },
		{ TEXT("A retry"), [](FStopScene& Scene) { Scene.Locomotion->ResetForRetry(); } } };
	// Both forepaws and a hind paw are in the air or land soon after this part of the walk.
	constexpr float WalkRounds = 1.25f;
	for (const int32 FramesAfterStop : { 0, 3 })
	{
		for (const FCase& Case : Cases)
		{
			FStopScene Scene;
			if (!Scene.Spawn(*this))
			{
				return false;
			}
			Scene.WalkTo(WalkRounds * Scene.Settings->WalkMontage->GetPlayLength());
			const int32 Before = Scene.Steps().Num();
			Scene.Locomotion->StopMoving();
			for (int32 Frame = 0; Frame < FramesAfterStop; ++Frame)
			{
				Scene.Tick();
			}
			TestEqual(FString::Printf(TEXT("%s, %d frames after the stop: no paw has landed yet"), Case.Name, FramesAfterStop), Scene.Steps().Num(), Before);
			Case.Start(Scene);
			for (float Seconds = 0.f; Seconds < Scene.Settings->WalkBlendOut; Seconds += TickSeconds)
			{
				Scene.Tick();
			}
			const int32 Heard = Scene.Steps().Num() - Before;
			const FString What = FString::Printf(TEXT("%s, %d frames after the stop: %d steps while the walk blends out"), Case.Name, FramesAfterStop, Heard);
			AddInfo(What);
			TestTrue(What, &Case == &Cases[0] ? Heard > 0 : Heard == 0);
		}
	}
	return true;
}

#endif
