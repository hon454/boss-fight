#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFBossAttackAbility.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Arena/BFArenaBoundary.h"
#include "Arena/BFArenaBoundarySettings.h"
#include "Boss/BFBossAimRules.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossCombatSettings.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerMovementSettings.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "MotionWarpingComponent.h"
#include "Tests/BFTestDummies.h"
#include "Tests/BFTestStateTree.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonRushComboReachTest, "BossFight.Dragon.RushCombo.HitsEverywhereItIsPicked",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonRushComboStrikeTest, "BossFight.Dragon.RushCombo.NoStrikePassesThroughAPlayer",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonRushComboWayTest, "BossFight.Dragon.RushCombo.GoesTheWayOfItsClip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossAimRulesTest, "BossFight.Boss.AimRules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonRushComboRunnerTest, "BossFight.Dragon.RushCombo.HitsAPlayerWhoKeepsRunning",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonRushComboLockTest, "BossFight.Dragon.RushCombo.AimsEachStrikeUntilItsLock",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonRushComboBoundaryTest, "BossFight.Dragon.RushCombo.StaysInsideItsRing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonRushComboForgetTest, "BossFight.Dragon.RushCombo.ForgetsItsAims",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonRushComboTestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const AttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_RushCombo.DA_Dragon_Attack_RushCombo");
	// The lowest frame rate the attacks must hit at.
	constexpr float ThirtyFps = 30.f;
	const TCHAR* const BoundarySettingsPath = TEXT("/Game/_BossFight/Maps/DA_Arena_Boundary.DA_Arena_Boundary");
	const TCHAR* const TreePath = TEXT("/Game/_BossFight/Dragon/AI/ST_Dragon.ST_Dragon");

	struct FOptions
	{
		float FramesPerSecond = ThirtyFps;
		// A shorter first frame moves every later frame to another part of the strikes.
		float FirstFrame = 0.f;
		// Without them the dragon goes the way of its clip, wherever the target is.
		bool bAims = true;
		bool bBoundary = false;
		// The dragon starts here and faces +X.
		FVector Start = FVector::ZeroVector;
		// The place of the one whom the dragon attacks, by the montage's position.
		TFunction<FVector(float Position)> Target;
		// The others stand at their places.
		TArray<FVector> Others;
		// True ends the run early.
		TFunction<bool(float Position, ABFBossCharacter& Dragon)> OnFrame;
	};

	struct FRun
	{
		// The target's hits in each hit window, and those of each of the others.
		TArray<int32> TargetHits;
		TArray<TArray<int32>> Hits;
		TArray<FFloatInterval> Windows;
		float FarthestFromCentre = 0.f;
		FVector End = FVector::ZeroVector;
		float YawAtLock = 0.f;
		float EndYaw = 0.f;
		// From the end of the last hit window to the end of the attack.
		float SecondsAfterHits = 0.f;
	};

	FVector At(float Distance, float Degrees)
	{
		return FRotator(0.f, Degrees, 0.f).Vector() * Distance;
	}

	bool PlayRush(FAutomationTestBase& Test, const FOptions& Options, FRun& OutRun)
	{
		const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
		UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
		if (!Test.TestNotNull(TEXT("The attack loads"), Attack) || !Test.TestNotNull(TEXT("The attack has a montage"), Attack->Montage.Get()) || !Test.TestNotNull(TEXT("The dragon's class loads"), DragonClass))
		{
			return false;
		}
		if (!Options.bAims)
		{
			UBFBossAttackDefinition* Unaimed = DuplicateObject<UBFBossAttackDefinition>(Attack, GetTransientPackage());
			Unaimed->Aims.Reset();
			Attack = Unaimed;
		}
		TArray<FFloatInterval>& Windows = OutRun.Windows;
		UBFBossAttackAbility::FindAttackIntervals(*Attack->Montage, Windows);
		if (!Test.TestEqual(TEXT("Hit windows"), Windows.Num(), 3))
		{
			return false;
		}
		const float LockAt = Windows[0].Min - Attack->FacingLockLead;

		FBFTestWorld World;
		if (Options.bBoundary)
		{
			ABFArenaBoundary* Boundary = World.Get()->SpawnActorDeferred<ABFArenaBoundary>(ABFArenaBoundary::StaticClass(), FTransform::Identity, nullptr, nullptr,
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			Boundary->SetSettings(LoadObject<UBFArenaBoundarySettings>(nullptr, BoundarySettingsPath));
			Boundary->FinishSpawning(FTransform::Identity);
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.CustomPreSpawnInitialization = [](AActor* Actor)
		{
			ABFBossCharacter* Boss = CastChecked<ABFBossCharacter>(Actor);
			Boss->AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
			Boss->bStartAIOnBeginPlay = false;
		};
		ABFBossCharacter* Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform(Options.Start), Params);
		UAnimInstance* AnimInstance = Dragon ? Dragon->GetMesh()->GetAnimInstance() : nullptr;
		if (!Test.TestNotNull(TEXT("Dragon spawns with its anim instance"), AnimInstance))
		{
			return false;
		}
		Dragon->GetCharacterMovement()->GravityScale = 0.f;
		// The first is the target.
		TBFTestDummies<> Players;
		Players.Add(World, Options.Target(0.f));
		// All stand on the dragon's ground.
		const FVector Ground(0.f, 0.f, Players.Get(0).GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		Players.Move(0, Options.Target(0.f) + Ground);
		Players.HoldPlaces();
		OutRun.TargetHits.Init(0, Windows.Num());
		for (const FVector& Place : Options.Others)
		{
			Players.Add(World, Place + Ground);
			OutRun.Hits.AddDefaulted_GetRef().Init(0, Windows.Num());
		}
		if (!Test.TestTrue(TEXT("The attack starts"), Dragon->GetCombat()->StartAttack(&Players.Get(0), Attack)))
		{
			return false;
		}

		for (int32 Frame = 0; Frame < 10 * FMath::RoundToInt32(Options.FramesPerSecond); ++Frame)
		{
			const float Before = AnimInstance->Montage_GetPosition(Attack->Montage);
			Players.Move(0, Options.Target(Before) + Ground);
			Players.HoldPlaces();
			if (Before < LockAt)
			{
				OutRun.YawAtLock = Dragon->GetActorRotation().Yaw;
			}
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, Frame == 0 && Options.FirstFrame > 0.f ? Options.FirstFrame : 1.f / Options.FramesPerSecond);
			if (!AnimInstance->Montage_IsPlaying(Attack->Montage))
			{
				return true;
			}
			OutRun.End = Dragon->GetActorLocation();
			OutRun.EndYaw = Dragon->GetActorRotation().Yaw;
			OutRun.FarthestFromCentre = FMath::Max(OutRun.FarthestFromCentre, static_cast<float>(OutRun.End.Size2D()));
			const float Position = AnimInstance->Montage_GetPosition(Attack->Montage);
			OutRun.SecondsAfterHits = FMath::Max(Position - Windows.Last().Max, 0.f);
			Players.ReadHits([&Test, &Windows, &OutRun, Before, Position](int32 Index)
			{
				const int32 Window = Windows.IndexOfByPredicate([Before, Position](const FFloatInterval& Candidate) { return Position >= Candidate.Min && Before <= Candidate.Max; });
				if (Test.TestTrue(FString::Printf(TEXT("The hit at %.3f is in a hit window"), Position), Window != INDEX_NONE))
				{
					++(Index == 0 ? OutRun.TargetHits : OutRun.Hits[Index - 1])[Window];
				}
			});
			if (Options.OnFrame && Options.OnFrame(Position, *Dragon))
			{
				return true;
			}
		}
		Test.AddError(TEXT("The rush did not end"));
		return false;
	}

	FString Describe(const TArray<int32>& WindowHits)
	{
		return FString::JoinBy(WindowHits, TEXT("/"), [](int32 Hits) { return FString::FromInt(Hits); });
	}

	enum class EWay
	{
		Toward,
		Away,
		Left,
		Right
	};

	const UBFPlayerMovementSettings* LoadMovement(FAutomationTestBase& Test)
	{
		const UBFPlayerMovementSettings* Movement = LoadObject<UBFPlayerMovementSettings>(nullptr, TEXT("/Game/_BossFight/Player/Data/DA_PlayerMovement.DA_PlayerMovement"));
		return Test.TestTrue(TEXT("The player's movement settings load, with a speed and an acceleration"), Movement && Movement->RunSpeed > 0.f && Movement->MaxAcceleration > 0.f) ? Movement : nullptr;
	}

	// A player who runs from the first frame on, Distance ahead of the dragon's start: straight, or around that start.
	// bFromStanding: the player gathers speed from that frame on. Otherwise the player already has the full speed there.
	FVector RunFrom(const UBFPlayerMovementSettings& Movement, float Distance, EWay Way, bool bFromStanding, float Seconds)
	{
		const float Gathering = bFromStanding ? FMath::Min(Seconds, Movement.RunSpeed / Movement.MaxAcceleration) : 0.f;
		const float Run = 0.5f * Movement.MaxAcceleration * FMath::Square(Gathering) + Movement.RunSpeed * (Seconds - Gathering);
		if (Way == EWay::Toward || Way == EWay::Away)
		{
			return At(Distance + (Way == EWay::Toward ? -Run : Run), 0.f);
		}
		return At(Distance, FMath::RadiansToDegrees((Way == EWay::Left ? -1.f : 1.f) * Run / Distance));
	}

	const FMotionWarpingTarget* FindAimTarget(const ABFBossCharacter& Dragon, const FBFBossAim& Aim)
	{
		const UMotionWarpingComponent* MotionWarping = Dragon.FindComponentByClass<UMotionWarpingComponent>();
		return MotionWarping ? MotionWarping->FindWarpTarget(Aim.WarpTarget) : nullptr;
	}
}

bool FBFDragonRushComboReachTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonRushComboTestData;

	const UStateTree* Tree = LoadObject<UStateTree>(nullptr, TreePath);
	if (!TestNotNull(TEXT("The tree loads"), Tree))
	{
		return false;
	}
	const FCompactStateTreeState* State = BFTestStateTree::FindState(*Tree, TEXT("RushCombo"));
	const TOptional<BFTestStateTree::FBFTestPickRange> Range = State ? BFTestStateTree::ReadPickRange(*Tree, *State) : TOptional<BFTestStateTree::FBFTestPickRange>();
	if (!TestTrue(TEXT("The tree picks RushCombo by two distances and an angle"), Range.IsSet() && Range->Nearest < Range->Farthest))
	{
		return false;
	}
	for (const float Degrees : { 0.f, -Range->WidestAngle, Range->WidestAngle })
	{
		const float Step = Degrees == 0.f ? 100.f : Range->Farthest - Range->Nearest;
		for (float Distance = Range->Nearest; Distance < Range->Farthest + 1.f; Distance += Step)
		{
			FOptions Options;
			Options.Target = [Distance, Degrees](float) { return At(Distance, Degrees); };
			FRun Run;
			if (!PlayRush(*this, Options, Run))
			{
				return false;
			}
			const FString Case = FString::Printf(TEXT("%.0f cm, %.0f degrees: hits %s"), Distance, Degrees, *Describe(Run.TargetHits));
			AddInfo(Case);
			TestTrue(Case + TEXT(", at least one where the tree picks it"), Run.TargetHits.ContainsByPredicate([](int32 Hits) { return Hits > 0; }));
			TestFalse(Case + TEXT(", one in a window at most"), Run.TargetHits.ContainsByPredicate([](int32 Hits) { return Hits > 1; }));
		}
	}
	return true;
}

bool FBFDragonRushComboStrikeTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonRushComboTestData;

	// One for each strike, ahead of and to the right of the place that the dragon leaps from. The third is under the claw as it passes overhead.
	const FVector Spots[] = { FVector(2550.f, -100.f, 0.f), FVector(3150.f, 100.f, 0.f), FVector(3500.f, 0.f, 0.f) };
	constexpr int32 Phases = 4;
	for (int32 Phase = 0; Phase < Phases; ++Phase)
	{
		FOptions Options;
		Options.FirstFrame = (Phase + 1.f) / Phases / ThirtyFps;
		Options.bAims = false;
		Options.Target = [](float) { return At(6000.f, 0.f); };
		Options.Others = TArray<FVector>(Spots, UE_ARRAY_COUNT(Spots));
		FRun Run;
		if (!PlayRush(*this, Options, Run))
		{
			return false;
		}
		for (int32 Strike = 0; Strike < UE_ARRAY_COUNT(Spots); ++Strike)
		{
			TestEqual(FString::Printf(TEXT("Hits of strike %d at %s, first frame %.4f s (%s)"), Strike + 1, *Spots[Strike].ToCompactString(), Options.FirstFrame, *Describe(Run.Hits[Strike])), Run.Hits[Strike][Strike], 1);
		}
	}
	return true;
}

bool FBFDragonRushComboWayTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonRushComboTestData;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	const UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
	const ABFBossCharacter* Dragon = DragonClass ? GetDefault<ABFBossCharacter>(DragonClass) : nullptr;
	const UBFBossCombatSettings* Combat = Dragon && Dragon->GetCombat() ? Dragon->GetCombat()->GetSettings() : nullptr;
	if (!TestNotNull(TEXT("The attack loads"), Attack) || !TestNotNull(TEXT("The attack has a montage"), Attack->Montage.Get()) || !TestNotNull(TEXT("The dragon has combat settings"), Combat))
	{
		return false;
	}
	const FVector ClipEnd = Attack->Montage->ExtractRootMotionFromTrackRange(0.f, Attack->Montage->GetPlayLength(), FAnimExtractContext()).GetTranslation();
	const float Leap = UBFBossAttackAbility::FindFirstHitWindowStart(*Attack->Montage) - Attack->FacingLockLead;
	constexpr float PlayerAngle = 20.f;
	FRun Run;
	FOptions Options;
	Options.FramesPerSecond = 60.f;
	// The limits of the aims count from this way.
	Options.bAims = false;
	// The player runs off to the side as soon as the dragon leaps.
	Options.Target = [Leap](float Position) { return At(2800.f, PlayerAngle) + FVector(0.f, 650.f, 0.f) * FMath::Max(Position - Leap, 0.f); };
	if (!PlayRush(*this, Options, Run))
	{
		return false;
	}
	TestEqual(TEXT("The dragon looks at the player as it leaps"), Run.YawAtLock, PlayerAngle, 1.f);
	// The mesh looks along its Y, and its X is the dragon's left.
	const FVector Expected = FRotator(0.f, Run.YawAtLock, 0.f).RotateVector(FVector(ClipEnd.Y, -ClipEnd.X, 0.f));
	TestTrue(FString::Printf(TEXT("The dragon ends where the clip does (%s, the clip %s)"), *Run.End.ToCompactString(), *Expected.ToCompactString()), FVector::Dist2D(Run.End, Expected) < 50.f);
	TestEqual(TEXT("The dragon turns 180 degrees from the leap to the end"), FMath::Abs(FMath::FindDeltaAngleDegrees(Run.YawAtLock, Run.EndYaw)), 180.f, 2.f);

	const float Rest = Run.SecondsAfterHits + Combat->RecoverSeconds - Combat->RecoverDeviationSeconds;
	TestTrue(FString::Printf(TEXT("At least 1.5 s from the last hit window to the next attack (%.2f s)"), Rest), Rest >= 1.5f);
	return true;
}

bool FBFBossAimRulesTest::RunTest(const FString& Parameters)
{
	FBFBossAim Aim;
	Aim.Reach = FVector(1500.f, 0.f, 0.f);
	Aim.Pivot = FVector(-600.f, 200.f, 0.f);
	Aim.Farthest = FVector(1400.f, 0.f, 0.f);
	Aim.MaxShorter = 600.f;
	Aim.MaxLonger = 180.f;
	Aim.MaxTurn = 20.f;
	const auto Open = [](const FVector&, const FVector&) { return 1.e6f; };
	// The second turn crosses 180 degrees.
	for (const float ClipYaw : { 0.f, 175.f })
	{
		const FTransform ClipEnd(FRotator(0.f, ClipYaw, 0.f), FVector(1000.f, 300.f, 90.f));
		const FVector Pivot = ClipEnd.TransformPosition(Aim.Pivot);
		const FVector ToReach = ClipEnd.TransformPosition(Aim.Reach) - Pivot;
		// Turned and farther from the pivot than the clip's own place, on another height.
		const auto Place = [&](float Turn, float Farther) { return Pivot + FRotator(0.f, Turn, 0.f).RotateVector(ToReach.GetSafeNormal() * (ToReach.Size() + Farther)) - FVector(0.f, 0.f, 50.f); };
		struct FCase
		{
			const TCHAR* Name;
			float Turn;
			float Farther;
			float ExpectedTurn;
			float ExpectedFarther;
		};
		for (const FCase& Case : { FCase{ TEXT("at the clip's own place"), 0.f, 0.f, 0.f, 0.f }, FCase{ TEXT("a little beside and farther"), 12.f, 150.f, 12.f, 150.f },
			FCase{ TEXT("nearer on the other side"), -15.f, -400.f, -15.f, -400.f }, FCase{ TEXT("too far away"), 40.f, 900.f, 20.f, 180.f }, FCase{ TEXT("too near"), -40.f, -1500.f, -20.f, -600.f } })
		{
			const FTransform End = BFBossAimRules::PlanEnd(Aim, ClipEnd, Place(Case.Turn, Case.Farther), Open);
			const FString Name = FString::Printf(TEXT("A target %s, clip yaw %.0f"), Case.Name, ClipYaw);
			TestEqual(Name + TEXT(": the turn"), FMath::FindDeltaAngleDegrees(ClipEnd.Rotator().Yaw, End.Rotator().Yaw), static_cast<double>(Case.ExpectedTurn), 0.01);
			const FVector Reached = End.TransformPosition(Aim.Reach);
			const FVector Expected = Place(Case.ExpectedTurn, Case.ExpectedFarther);
			TestTrue(FString::Printf(TEXT("%s: the strike comes to %s, expected %s"), *Name, *Reached.ToCompactString(), *Expected.ToCompactString()), FVector::Dist2D(Reached, Expected) < 0.1);
			TestEqual(Name + TEXT(": the paw that stands moves only as much as the way changes"), FVector::Dist2D(End.TransformPosition(Aim.Pivot), Pivot), static_cast<double>(FMath::Abs(Case.ExpectedFarther)), 0.1);
			TestEqual(Name + TEXT(": the root's height"), End.GetLocation().Z, ClipEnd.GetLocation().Z, 0.01);
		}
		const FVector Farthest = ClipEnd.TransformPosition(Aim.Farthest);
		const auto Wall = [&Farthest](const FVector& Start, const FVector&) { return static_cast<float>(FMath::Max(50.0 - FVector::Dist2D(Start, Farthest), 0.0)); };
		TestEqual(TEXT("The longer way stops where the farthest place of the clip meets the wall"), FVector::Dist2D(BFBossAimRules::PlanEnd(Aim, ClipEnd, Place(0.f, 900.f), Wall).GetLocation(), ClipEnd.GetLocation()), 50.0, 0.1);
		TestEqual(TEXT("The wall leaves a shorter way as it is"), FVector::Dist2D(BFBossAimRules::PlanEnd(Aim, ClipEnd, Place(0.f, -400.f), Wall).GetLocation(), ClipEnd.GetLocation()), 400.0, 0.1);
		TestTrue(TEXT("A target on the pivot keeps the clip's way"), BFBossAimRules::PlanEnd(Aim, ClipEnd, Pivot, Open).Equals(ClipEnd));
	}
	return true;
}

// Spec Q-100 AC1.
bool FBFDragonRushComboRunnerTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonRushComboTestData;

	const UBFPlayerMovementSettings* Movement = LoadMovement(*this);
	if (!Movement)
	{
		return false;
	}
	struct FCase
	{
		const TCHAR* Name;
		EWay Way;
		float Distance;
		bool bFromStanding = false;
		// The last claw that may be the first to hit.
		int32 Claws = 2;
	};
	// Away from 24 m, the second claw reaches only the one who still had to gather speed.
	for (const FCase& Case : { FCase{ TEXT("toward the dragon"), EWay::Toward, 2400.f }, FCase{ TEXT("toward the dragon"), EWay::Toward, 2700.f }, FCase{ TEXT("toward the dragon"), EWay::Toward, 3300.f },
		FCase{ TEXT("away, from standing,"), EWay::Away, 2400.f, true }, FCase{ TEXT("away, already at full speed,"), EWay::Away, 2400.f, false, 3 },
		FCase{ TEXT("to the dragon's left"), EWay::Left, 2400.f }, FCase{ TEXT("to the dragon's left"), EWay::Left, 3300.f }, FCase{ TEXT("to the dragon's right"), EWay::Right, 2400.f },
		FCase{ TEXT("to the dragon's right"), EWay::Right, 3300.f } })
	{
		FOptions Options;
		Options.Target = [&Case, Movement](float Position) { return RunFrom(*Movement, Case.Distance, Case.Way, Case.bFromStanding, Position); };
		FRun Run;
		if (!PlayRush(*this, Options, Run))
		{
			return false;
		}
		const FString Name = FString::Printf(TEXT("A player who runs %s from %.0f cm: hits %s"), Case.Name, Case.Distance, *Describe(Run.TargetHits));
		AddInfo(Name);
		const int32 First = Run.TargetHits.IndexOfByPredicate([](int32 Hits) { return Hits > 0; });
		TestTrue(FString::Printf(TEXT("%s, one of the first %d claws hits"), *Name, Case.Claws), First != INDEX_NONE && First < Case.Claws);
	}
	return true;
}

// Spec Q-100 AC1, AC2.
bool FBFDragonRushComboLockTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonRushComboTestData;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	if (!TestTrue(TEXT("The attack and its montage load"), Attack && Attack->Montage))
	{
		return false;
	}
	constexpr float LongestAim = 0.35f;
	TArray<FFloatInterval> Windows;
	UBFBossAttackAbility::FindAttackIntervals(*Attack->Montage, Windows);
	if (!TestEqual(TEXT("Each strike has its aim"), Attack->Aims.Num(), Windows.Num()))
	{
		return false;
	}
	TArray<FVector> Last;
	Last.Init(FVector::ZeroVector, Windows.Num());
	TArray<float> LastChange;
	LastChange.Init(0.f, Windows.Num());
	FOptions Options;
	Options.FramesPerSecond = 60.f;
	// Never still, and within the reach of every aim.
	Options.Target = [](float Position) { return At(2700.f + 100.f * FMath::Sin(12.f * Position), 3.f * FMath::Cos(12.f * Position)); };
	Options.OnFrame = [&](float Position, ABFBossCharacter& Dragon)
	{
		for (int32 Index = 0; Index < Windows.Num(); ++Index)
		{
			const FMotionWarpingTarget* Target = FindAimTarget(Dragon, Attack->Aims[Index]);
			if (Target && !Target->Location.Equals(Last[Index], 0.01))
			{
				Last[Index] = Target->Location;
				LastChange[Index] = Position;
			}
		}
		return false;
	};
	FRun Run;
	if (!PlayRush(*this, Options, Run))
	{
		return false;
	}
	for (int32 Index = 0; Index < Windows.Num(); ++Index)
	{
		const float Lead = Windows[Index].Min - LastChange[Index];
		// The montage advances after the aim reads it, by a frame.
		TestTrue(FString::Printf(TEXT("Strike %d: the aim last changes %.3f s before its hits, just before %.2f s"), Index + 1, Lead, LongestAim), Lead >= LongestAim - 1.f / 60.f && Lead < LongestAim + 3.f / 60.f);
	}
	return true;
}

// Spec Q-100 AC4: where the clip's own way still fits, a player who runs on to the wall.
bool FBFDragonRushComboBoundaryTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonRushComboTestData;

	const UBFArenaBoundarySettings* Boundary = LoadObject<UBFArenaBoundarySettings>(nullptr, BoundarySettingsPath);
	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	const UBFPlayerMovementSettings* Movement = LoadMovement(*this);
	if (!TestTrue(TEXT("The boundary and the attack load"), Boundary && Attack && Attack->Montage && !Attack->Aims.IsEmpty()) || !Movement)
	{
		return false;
	}
	const float Ring = Boundary->Radius - Boundary->BossMargin;
	const FBFBossAim& Leap = Attack->Aims[0];
	const float Limit = Ring - Leap.ArenaMargin;
	// The mesh looks along its Y.
	float ClipLength = 0.f;
	for (float Position = 0.f; Position < Attack->Montage->GetPlayLength(); Position += 1.f / ThirtyFps)
	{
		ClipLength = FMath::Max(ClipLength, static_cast<float>(Attack->Montage->ExtractRootMotionFromTrackRange(0.f, Position, FAnimExtractContext()).GetTranslation().Y));
	}
	FOptions Options;
	Options.bBoundary = true;
	Options.Start = FVector(Limit - ClipLength - 50.f, 0.f, 0.f);
	Options.Target = [&Options, Movement](float Position) { return Options.Start + RunFrom(*Movement, 2400.f, EWay::Away, false, Position); };
	FRun Run;
	bool bThroughTheHits = false;
	float FarthestAim = 0.f;
	Options.OnFrame = [&](float Position, ABFBossCharacter& Dragon)
	{
		if (const FMotionWarpingTarget* Target = FindAimTarget(Dragon, Leap))
		{
			FarthestAim = FMath::Max(FarthestAim, static_cast<float>(FTransform(Target->Rotation, Target->Location).TransformPosition(Leap.Farthest).Size2D()));
		}
		bThroughTheHits |= Position > Run.Windows.Last().Max;
		return false;
	};
	if (!PlayRush(*this, Options, Run))
	{
		return false;
	}
	TestTrue(TEXT("The attack plays through its hit windows"), bThroughTheHits);
	TestTrue(FString::Printf(TEXT("The leap is aimed to stay %.0f cm inside the ring (%.1f cm from the centre, limit %.1f cm)"), Leap.ArenaMargin, FarthestAim, Limit), FarthestAim > 0.f && FarthestAim < Limit + 1.f);
	TestTrue(FString::Printf(TEXT("The root stays inside the ring (%.1f cm from the centre, ring %.1f cm)"), Run.FarthestFromCentre, Ring), Run.FarthestFromCentre < Ring);
	return true;
}

// Whatever ends the rush takes the targets with it, so no later montage warps to them.
bool FBFDragonRushComboForgetTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonRushComboTestData;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	if (!TestTrue(TEXT("The attack and its montage load"), Attack && Attack->Montage))
	{
		return false;
	}
	struct FCase
	{
		const TCHAR* Name;
		TFunction<void(ABFBossCharacter&)> Cut;
	};
	const FCase Cases[] = {
		{ TEXT("cancelled"), [](ABFBossCharacter& Dragon) { Dragon.GetAbilitySystemComponent()->CancelAllAbilities(); } },
		{ TEXT("reset for a retry"), [](ABFBossCharacter& Dragon) { Dragon.ResetForRetry(); } },
		{ TEXT("replaced by the tracking of another attack"), [](ABFBossCharacter& Dragon) { Dragon.FindComponentByClass<UBFBossLocomotionComponent>()->BeginAttackTracking(nullptr, 0.f, 0.f, 0.f); } }
	};
	for (const FCase& Case : Cases)
	{
		const auto CountTargets = [Attack](const ABFBossCharacter& Dragon)
		{
			int32 Count = 0;
			for (const FBFBossAim& Aim : Attack->Aims)
			{
				Count += FindAimTarget(Dragon, Aim) ? 1 : 0;
			}
			return Count;
		};
		int32 During = -1;
		int32 After = -1;
		FOptions Options;
		Options.Target = [](float) { return At(2700.f, 0.f); };
		Options.OnFrame = [&](float Position, ABFBossCharacter& Dragon)
		{
			if (Position < 2.f)
			{
				return false;
			}
			During = CountTargets(Dragon);
			Case.Cut(Dragon);
			After = CountTargets(Dragon);
			return true;
		};
		FRun Run;
		if (!PlayRush(*this, Options, Run))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("Targets in the rush before it is %s"), Case.Name), During, Attack->Aims.Num());
		TestEqual(FString::Printf(TEXT("Targets after the rush is %s"), Case.Name), After, 0);
	}
	return true;
}

#endif
