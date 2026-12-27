#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/BFBossAttackAbility.h"
#include "AbilitySystem/BFGameplayCueNotify_Looping.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Arena/BFArenaBoundary.h"
#include "Arena/BFArenaBoundaryRules.h"
#include "Arena/BFArenaBoundarySettings.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossDiveRules.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "Character/BFBossCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayCueManager.h"
#include "MotionWarpingComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"
#include "Tests/BFTestDummies.h"
#include "Tests/BFTestGuardedDummy.h"
#include "Tests/BFTestLoopingCue.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossDiveRulesTest, "BossFight.Dragon.DiveSlam.Path",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonDiveSlamReachTest, "BossFight.Dragon.DiveSlam.HitsOnceWhereTheTargetStood",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonDiveSlamLockTest, "BossFight.Dragon.DiveSlam.TurnsLateAndLocksOnce",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonDiveSlamWindowTest, "BossFight.Dragon.DiveSlam.HarmlessInTheAirAndAtRest",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonDiveSlamBoundaryTest, "BossFight.Dragon.DiveSlam.StopsInsideTheBoundary",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonDiveSlamForgetTest, "BossFight.Dragon.DiveSlam.LeavesNoWarpTarget",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonDiveSlamShockwaveTest, "BossFight.Dragon.DiveSlam.ShockwaveHitsUnderTheDragon",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonDiveSlamGapTest, "BossFight.Dragon.DiveSlam.BodyHitsOnlyCloseToTheBody",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonDiveSlamDustTest, "BossFight.Dragon.DiveSlam.DustIsAsWideAsTheHit",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonDiveSlamDustPlaceTest, "BossFight.Dragon.DiveSlam.DustBurstsWhereTheShockwaveDoes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonDiveSlamTestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const AttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_DiveSlam.DA_Dragon_Attack_DiveSlam");
	const TCHAR* const BoundarySettingsPath = TEXT("/Game/_BossFight/Maps/DA_Arena_Boundary.DA_Arena_Boundary");
	const TCHAR* const DustPath = TEXT("/Game/_BossFight/Dragon/FX/NS_Dragon_DiveSlamDust.NS_Dragon_DiveSlamDust");
	const TCHAR* const CuePath = TEXT("/Game/_BossFight/Dragon/Cues/GC_Dragon_DiveSlam.GC_Dragon_DiveSlam_C");
	const FName EndSection = TEXT("End");
	// How far the jump takes the root back, and how far short of the player the root is as the dragon strikes (spec Q-043).
	constexpr float JumpDistance = 3000.f;
	constexpr float StrikeGap = 1270.f;
	constexpr float StrikeGapTolerance = 50.f;
	// Times in the End section.
	constexpr float LockAt = 3.f / 24.f;
	constexpr float ImpactAt = 18.f / 24.f;
	constexpr float StopAt = 37.f / 24.f;
	constexpr float LongestShockwave = 0.15f;
	constexpr float SprintSpeed = 650.f;
	// The farthest that the body may be from a player whom it hits.
	constexpr float WidestGap = 150.f;
	// How far past its planned stop at the wall the root may come.
	constexpr float WallStopTolerance = 5.f;
	// How far short of the ring's face a body that runs into it may stand.
	constexpr float RingContactTolerance = 1.f;
	// How far from the middle of the shockwave the dust may burst.
	constexpr float DustPlaceTolerance = 1.f;

	// Where a player stands. Position is the montage's. The bodies do not push the player in these tests.
	using FPlayerPath = TFunction<FVector(float Position, const ABFBossCharacter& Dragon)>;

	struct FOptions
	{
		bool bHang = false;
		float FramesPerSecond = 60.f;
		bool bBoundary = false;
		// The dragon starts here and faces +X.
		FVector Start = FVector::ZeroVector;
		// The player whom the dragon attacks.
		FPlayerPath Player;
		// More players in the same dive, whom it does not follow. Only the first player's place decides where it goes.
		TArray<FPlayerPath> Others;
		// True ends the run early.
		TFunction<bool(float Position, ABFBossCharacter& Dragon)> OnFrame;
	};

	struct FPlayerHits
	{
		TArray<float> HitTimes;
		// Whether each hit is guarded from any side, as the shockwave is and the body is not.
		TArray<bool> GuardedFromAnySide;
		// From the body's surface to the player in the frame of the last hit.
		float BodyGap = 0.f;
	};

	struct FRun : FPlayerHits
	{
		TArray<FPlayerHits> Others;
		FVector PlayerAtLock = FVector::ZeroVector;
		FVector RootAtImpact = FVector::ZeroVector;
		float ImpactError = UE_BIG_NUMBER;
		float YawAtStart = 0.f;
		// The largest turn from the first frame until tracking starts, then the one until the lock, then the one after it.
		float EarlyTurn = 0.f;
		float TrackingTurn = 0.f;
		float LateTurn = 0.f;
		float YawAtLock = 0.f;
		float FarthestFromCentre = 0.f;
	};

	float EndStart(const UAnimMontage& Montage)
	{
		return Montage.GetAnimCompositeSection(Montage.GetSectionIndex(EndSection)).GetTime();
	}

	FVector Ahead(float Distance, float Side = 0.f)
	{
		return FVector(Distance, Side, 0.f);
	}

	// The body is the physics asset's.
	float GetBodyGap(const ABFBossCharacter& Dragon, const ACharacter& Player)
	{
		float Radius = 0.f;
		float HalfHeight = 0.f;
		Player.GetCapsuleComponent()->GetScaledCapsuleSize(Radius, HalfHeight);
		float Nearest = UE_BIG_NUMBER;
		for (const float Height : { Radius - HalfHeight, 0.f, HalfHeight - Radius })
		{
			FClosestPointOnPhysicsAsset Closest;
			if (Dragon.GetMesh()->GetClosestPointOnPhysicsAsset(Player.GetActorLocation() + FVector(0.f, 0.f, Height), Closest, false))
			{
				Nearest = FMath::Min(Nearest, Closest.Distance);
			}
		}
		return FMath::Max(Nearest - Radius, 0.f);
	}

	int32 CountWarpTargets(const ABFBossCharacter& Dragon, const FBFBossDive& Dive)
	{
		const UMotionWarpingComponent* MotionWarping = Dragon.FindComponentByClass<UMotionWarpingComponent>();
		int32 Count = 0;
		for (const FName Name : { Dive.GlideTarget, Dive.ImpactTarget, Dive.StopTarget })
		{
			Count += MotionWarping && MotionWarping->FindWarpTarget(Name) ? 1 : 0;
		}
		return Count;
	}

	bool PlayDive(FAutomationTestBase& Test, const FOptions& Options, FRun& OutRun)
	{
		const UBFBossAttackDefinition* Source = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
		UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
		if (!Test.TestNotNull(TEXT("The attack loads"), Source) || !Test.TestNotNull(TEXT("The dragon's class loads"), DragonClass))
		{
			return false;
		}
		UBFBossAttackDefinition* Attack = DuplicateObject<UBFBossAttackDefinition>(Source, GetTransientPackage());
		Attack->OptionalLinkChance = Options.bHang ? 0.f : 1.f;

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
		// The first is the player whom the dragon attacks.
		TArray<FPlayerPath> Paths = { Options.Player };
		Paths.Append(Options.Others);
		OutRun.Others.SetNum(Options.Others.Num());
		TBFTestDummies<ABFTestGuardedDummy> Players;
		FVector Ground = FVector::ZeroVector;
		for (const FPlayerPath& Path : Paths)
		{
			const ABFTestGuardedDummy& Player = Players.Add(World, Path(0.f, *Dragon));
			// All stand on the dragon's ground.
			Ground.Z = Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		}
		const auto PlacePlayers = [&](float Position)
		{
			for (int32 Index = 0; Index < Paths.Num(); ++Index)
			{
				Players.Move(Index, Paths[Index](Position, *Dragon) + Ground);
			}
			Players.HoldPlaces();
		};
		PlacePlayers(0.f);
		OutRun.YawAtStart = Dragon->GetActorRotation().Yaw;
		if (!Test.TestTrue(TEXT("The attack starts"), Dragon->GetCombat()->StartAttack(&Players.Get(0), Attack)))
		{
			return false;
		}
		const float TickSeconds = 1.f / Options.FramesPerSecond;
		const float End = EndStart(*Attack->Montage);
		const auto Turn = [Dragon](float From) { return FMath::Abs(FMath::FindDeltaAngleDegrees(From, static_cast<float>(Dragon->GetActorRotation().Yaw))); };
		bool bLocked = false;
		for (int32 Frame = 0; Frame < 15 * FMath::RoundToInt32(Options.FramesPerSecond); ++Frame)
		{
			const float Before = AnimInstance->Montage_GetPosition(Attack->Montage);
			PlacePlayers(Before);
			const FVector RootBefore = Dragon->GetActorLocation();
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, TickSeconds);
			if (!AnimInstance->Montage_IsPlaying(Attack->Montage))
			{
				return true;
			}
			const float Position = AnimInstance->Montage_GetPosition(Attack->Montage);
			const FVector Root = Dragon->GetActorLocation();
			OutRun.FarthestFromCentre = FMath::Max(OutRun.FarthestFromCentre, static_cast<float>(Root.Size2D()));
			if (Position < Attack->TrackingStart)
			{
				OutRun.EarlyTurn = FMath::Max(OutRun.EarlyTurn, Turn(OutRun.YawAtStart));
			}
			if (Before < End + LockAt)
			{
				OutRun.PlayerAtLock = Players.Get(0).GetActorLocation();
			}
			else if (!bLocked)
			{
				bLocked = true;
				OutRun.YawAtLock = Dragon->GetActorRotation().Yaw;
				OutRun.TrackingTurn = Turn(OutRun.YawAtStart);
			}
			else
			{
				OutRun.LateTurn = FMath::Max(OutRun.LateTurn, Turn(OutRun.YawAtLock));
			}
			if (Before < End + ImpactAt && Position >= End + ImpactAt)
			{
				OutRun.RootAtImpact = FMath::Lerp(RootBefore, Root, (End + ImpactAt - Before) / (Position - Before));
			}
			const auto HitsOf = [&OutRun](int32 Index) -> FPlayerHits& { return Index == 0 ? static_cast<FPlayerHits&>(OutRun) : OutRun.Others[Index - 1]; };
			Players.ReadHits([&](int32 Index)
			{
				HitsOf(Index).HitTimes.Add(Position - End);
				HitsOf(Index).BodyGap = GetBodyGap(*Dragon, Players.Get(Index));
			});
			for (int32 Index = 0; Index < Players.Num(); ++Index)
			{
				HitsOf(Index).GuardedFromAnySide = Players.Get(Index).GuardedFromAnySide;
			}
			if (Options.OnFrame && Options.OnFrame(Position, *Dragon))
			{
				return true;
			}
		}
		Test.AddError(TEXT("The dive did not end"));
		return false;
	}

	float StrikeDistance(const FRun& Run)
	{
		return FVector::Dist2D(Run.RootAtImpact, Run.PlayerAtLock);
	}

	bool ReadDust(FAutomationTestBase& Test, const TCHAR* Name, float& OutValue)
	{
		const UNiagaraSystem* Dust = LoadObject<UNiagaraSystem>(nullptr, DustPath);
		const uint8* Data = Dust ? Dust->GetExposedParameters().GetParameterData(FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), Name)) : nullptr;
		if (!Test.TestNotNull(FString::Printf(TEXT("The dust has %s"), Name), Data))
		{
			return false;
		}
		FMemory::Memcpy(&OutValue, Data, sizeof(OutValue));
		return true;
	}
}

bool FBFBossDiveRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFBossDiveRules;

	FBFBossDive Dive;
	Dive.ImpactReach = 1270.f;
	Dive.GlideShare = 0.8f;
	Dive.MinDistance = 2200.f;
	Dive.MaxDistance = 5800.f;
	const FBFBossDiveTravel Travel{ 1400.f, 2330.f, 4900.f };
	const FVector Root(1000.f, 200.f, 90.f);
	const FVector Facing = FVector::ForwardVector;
	const auto Open = [](const FVector&, const FVector&) { return 1.e6f; };
	const auto Plan = [&](const FVector& Target, TFunctionRef<float(const FVector&, const FVector&)> Room) { return PlanPath(Dive, Travel, Root, Facing, Target, Room); };

	const FBFBossDivePath Own = Plan(Root + FVector(3600.f, 0.f, -50.f), Open);
	TestTrue(TEXT("The clip's own distance keeps the clip's own way"), Own.Glide.Equals(Root + FVector(1400.f, 0.f, 0.f), 0.1f) && Own.Impact.Equals(Root + FVector(2330.f, 0.f, 0.f), 0.1f)
		&& Own.Stop.Equals(Root + FVector(4900.f, 0.f, 0.f), 0.1f));

	const FBFBossDivePath Far = Plan(Root + FVector(4600.f, 0.f, 0.f), Open);
	TestTrue(TEXT("Ten metres more move the strike by ten metres"), Far.Impact.Equals(Root + FVector(3330.f, 0.f, 0.f), 0.1f));
	TestTrue(TEXT("The glide takes four fifths of them"), Far.Glide.Equals(Root + FVector(2200.f, 0.f, 0.f), 0.1f));
	TestTrue(TEXT("The slide keeps its length"), Far.Stop.Equals(Far.Impact + FVector(2570.f, 0.f, 0.f), 0.1f));

	TestTrue(TEXT("A target too close is passed over"), Plan(Root + FVector(1000.f, 0.f, 0.f), Open).Impact.Equals(Root + FVector(930.f, 0.f, 0.f), 0.1f));
	TestTrue(TEXT("The dive falls short of a target too far"), Plan(Root + FVector(7000.f, 0.f, 0.f), Open).Impact.Equals(Root + FVector(4530.f, 0.f, 0.f), 0.1f));
	TestTrue(TEXT("The body strikes a target beside its line with the line's facing"), Plan(Root + FVector(3600.f, 500.f, 0.f), Open).Impact.Equals(Root + FVector(2330.f, 500.f, 0.f), 0.1f));
	TestTrue(TEXT("A target at the root is passed over"), Plan(Root, Open).Impact.Equals(Root + FVector(930.f, 0.f, 0.f), 0.1f));

	struct FPlace
	{
		const TCHAR* Name;
		FVector Target;
		FVector Impact;
	};
	for (const FPlace& Place : {
		FPlace{ TEXT("close and beside the root"), FVector(0.f, 300.f, 0.f), FVector(930.f, 300.f, 0.f) },
		FPlace{ TEXT("close and behind the root"), FVector(-400.f, -100.f, 0.f), FVector(930.f, -100.f, 0.f) },
		FPlace{ TEXT("24 m away at 40 degrees"), FVector(1838.5f, 1542.7f, 0.f), FVector(930.f, 1542.7f, 0.f) },
		FPlace{ TEXT("70 m away at 30 degrees"), FVector(6062.2f, 3500.f, 0.f), FVector(3752.9f, 2900.f, 0.f) } })
	{
		const FVector Way = Plan(Root + Place.Target, Open).Impact - Root;
		TestTrue(FString::Printf(TEXT("A target %s: the root goes (%.1f, %.1f), expected (%.1f, %.1f)"), Place.Name, Way.X, Way.Y, Place.Impact.X, Place.Impact.Y), Way.Equals(Place.Impact, 0.2f));
	}

	const auto Wall = [&Root](const FVector& Start, const FVector& Direction) { return Direction.X > 0.9f ? static_cast<float>(FMath::Max(Root.X + 3000.f - Start.X, 0.0)) : 1.e6f; };
	const FBFBossDivePath Short = Plan(Root + FVector(3600.f, 0.f, 0.f), Wall);
	TestTrue(TEXT("A wall ahead shortens the slide and leaves the strike"), Short.Impact.Equals(Own.Impact, 0.1f) && Short.Stop.Equals(Root + FVector(3000.f, 0.f, 0.f), 0.1f));
	const FBFBossDivePath Blocked = Plan(Root + FVector(5000.f, 0.f, 0.f), Wall);
	TestTrue(TEXT("A strike behind the wall is pulled in front of it"), Blocked.Impact.Equals(Root + FVector(3000.f, 0.f, 0.f), 0.1f) && Blocked.Stop.Equals(Blocked.Impact, 0.1f));
	return true;
}

// Spec Q-043 AC2, AC3: near and far, with and without the beat in the air, at 60 and 30 fps, each of them twice.
bool FBFDragonDiveSlamReachTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonDiveSlamTestData;

	struct FCase
	{
		float FramesPerSecond;
		bool bHang;
		float FromHover;
	};
	for (const FCase& Dive : { FCase{ 60.f, false, 2200.f }, FCase{ 60.f, true, 5000.f }, FCase{ 30.f, true, 2200.f }, FCase{ 30.f, false, 5000.f } })
	{
		FOptions Options;
		Options.FramesPerSecond = Dive.FramesPerSecond;
		Options.bHang = Dive.bHang;
		Options.Player = [&Dive](float, const ABFBossCharacter&) { return Ahead(Dive.FromHover - JumpDistance); };
		FRun Run;
		if (!PlayDive(*this, Options, Run))
		{
			return false;
		}
		const FString Case = FString::Printf(TEXT("%.0f cm from the hover, %s, %.0f fps"), Dive.FromHover, Dive.bHang ? TEXT("a beat in the air") : TEXT("no beat"), Dive.FramesPerSecond);
		AddInfo(FString::Printf(TEXT("%s: hit at %.3f, root %.1f cm short"), *Case, Run.HitTimes.IsEmpty() ? -1.f : Run.HitTimes[0], StrikeDistance(Run)));
		TestEqual(Case + TEXT(": hits"), Run.HitTimes.Num(), 1);
		TestTrue(Case + TEXT(": the body is guarded facing the dragon"), Run.GuardedFromAnySide == TArray<bool>{ false });
		TestEqual(Case + TEXT(": the root's distance to the player at the strike"), StrikeDistance(Run), StrikeGap, StrikeGapTolerance);
	}
	return true;
}

// Spec Q-043 AC2: a player who stands to the side, then runs after the lock.
bool FBFDragonDiveSlamLockTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonDiveSlamTestData;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	if (!TestNotNull(TEXT("The attack loads"), Attack))
	{
		return false;
	}
	const float Lock = EndStart(*Attack->Montage) + LockAt;
	for (const bool bHang : { false, true })
	{
		FOptions Options;
		Options.bHang = bHang;
		Options.Player = [Lock](float Position, const ABFBossCharacter&) { return Position < Lock ? Ahead(400.f, 1500.f) : Ahead(400.f, -1500.f); };
		FRun Run;
		if (!PlayDive(*this, Options, Run))
		{
			return false;
		}
		TestEqual(TEXT("The body keeps its facing while it jumps"), Run.EarlyTurn, 0.f, 0.01f);
		TestTrue(FString::Printf(TEXT("The body turns to the player before the lock (%.1f degrees)"), Run.TrackingTurn), Run.TrackingTurn > 20.f);
		TestEqual(TEXT("The body keeps its facing after the lock"), Run.LateTurn, 0.f, 0.01f);
		TestEqual(TEXT("The dragon strikes the place that the player left"), StrikeDistance(Run), StrikeGap, StrikeGapTolerance);
		TestEqual(TEXT("A player who is gone is not hit"), Run.HitTimes.Num(), 0);
	}
	return true;
}

// Spec Q-043 AC3: a player inside the body before the window opens and after the slide.
bool FBFDragonDiveSlamWindowTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonDiveSlamTestData;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	if (!TestNotNull(TEXT("The attack loads"), Attack))
	{
		return false;
	}
	const float End = EndStart(*Attack->Montage);
	const float Lock = End + LockAt;
	const float Opens = UBFBossAttackAbility::FindFirstHitWindowStart(*Attack->Montage);
	for (const bool bAtRest : { false, true })
	{
		FOptions Options;
		Options.Player = [bAtRest, End, Lock, Opens](float Position, const ABFBossCharacter& Dragon)
		{
			const bool bInBody = bAtRest ? Position > End + StopAt : Position > 0.5f && Position < Opens - 0.05f;
			// Out of the way of the dive only after it has locked: before that the dive would follow.
			return bInBody ? Dragon.GetMesh()->GetSocketLocation(TEXT("Spine_03")) : Position < Lock ? Ahead(600.f) : Ahead(600.f, 4000.f);
		};
		FRun Run;
		if (!PlayDive(*this, Options, Run))
		{
			return false;
		}
		TestEqual(bAtRest ? TEXT("Hits on a player in the body after the stop") : TEXT("Hits on a player in the body in the air"), Run.HitTimes.Num(), 0);
	}
	return true;
}

// Spec Q-043 AC5: the dragon faces straight out. The first player has no wall near, the second stands right before it.
bool FBFDragonDiveSlamBoundaryTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonDiveSlamTestData;

	const UBFArenaBoundarySettings* Boundary = LoadObject<UBFArenaBoundarySettings>(nullptr, BoundarySettingsPath);
	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	const UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
	if (!TestTrue(TEXT("The boundary, the attack and the dragon load"), Boundary && Attack && DragonClass))
	{
		return false;
	}
	const float CapsuleRadius = DragonClass->GetDefaultObject<ABFBossCharacter>()->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float BossRing = Boundary->Radius - Boundary->BossMargin;
	const float RingStop = BFArenaBoundaryRules::GetRingInnerDistance(BossRing, Boundary->RingSegments) - CapsuleRadius;
	const float RootLimit = BossRing - Attack->Dive.ArenaMargin + WallStopTolerance;
	TestTrue(FString::Printf(TEXT("The limit tells a planned stop from a stop against the ring (limit %.1f cm, against the ring %.1f cm)"), RootLimit, RingStop), RootLimit < RingStop - RingContactTolerance);

	float FirstHit = -1.f;
	for (const float FromCentre : { 2500.f, 4900.f })
	{
		FOptions Options;
		Options.bBoundary = true;
		Options.Start = Ahead(FromCentre - 900.f);
		Options.Player = [FromCentre](float, const ABFBossCharacter&) { return Ahead(FromCentre); };
		FRun Run;
		if (!PlayDive(*this, Options, Run))
		{
			return false;
		}
		const FString Case = FString::Printf(TEXT("A player %.0f cm from the centre"), FromCentre);
		AddInfo(FString::Printf(TEXT("%s: root at most %.1f cm from the centre, %.1f cm short at the strike"), *Case, Run.FarthestFromCentre, StrikeDistance(Run)));
		TestTrue(FString::Printf(TEXT("%s: the root stops where the dive planned (%.1f cm, limit %.1f cm)"), *Case, Run.FarthestFromCentre, RootLimit), Run.FarthestFromCentre < RootLimit);
		TestEqual(Case + TEXT(": the strike stays where the player is"), StrikeDistance(Run), StrikeGap, StrikeGapTolerance);
		if (TestEqual(Case + TEXT(": hits"), Run.HitTimes.Num(), 1))
		{
			FirstHit = FirstHit < 0.f ? Run.HitTimes[0] : FirstHit;
			TestEqual(Case + TEXT(": the strike keeps its time"), Run.HitTimes[0], FirstHit, 0.02f);
		}
	}
	return true;
}

// Spec Q-043 AC2: whatever ends the dive takes the targets with it, so no later montage warps to them.
bool FBFDragonDiveSlamForgetTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonDiveSlamTestData;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	if (!TestNotNull(TEXT("The attack loads"), Attack) || !TestTrue(TEXT("The attack names its three targets"), Attack->Dive.IsSet()))
	{
		return false;
	}
	const float CutAt = EndStart(*Attack->Montage) + 0.4f;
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
		int32 During = -1;
		int32 After = -1;
		FOptions Options;
		Options.Player = [](float, const ABFBossCharacter&) { return Ahead(600.f); };
		Options.OnFrame = [&](float Position, ABFBossCharacter& Dragon)
		{
			if (Position < CutAt)
			{
				return false;
			}
			During = CountWarpTargets(Dragon, Attack->Dive);
			Case.Cut(Dragon);
			After = CountWarpTargets(Dragon, Attack->Dive);
			return true;
		};
		FRun Run;
		if (!PlayDive(*this, Options, Run))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("Targets in the dive before it is %s"), Case.Name), During, 3);
		TestEqual(FString::Printf(TEXT("Targets after the dive is %s"), Case.Name), After, 0);
	}
	return true;
}

// Spec Q-043, the user's change of 2026-12-24: the ground around the root is hit at the strike, for a moment, once.
bool FBFDragonDiveSlamShockwaveTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonDiveSlamTestData;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	if (!TestNotNull(TEXT("The attack loads"), Attack))
	{
		return false;
	}
	const float End = EndStart(*Attack->Montage);
	const float Lock = End + LockAt;
	const float Impact = End + ImpactAt;
	for (const float FramesPerSecond : { 60.f, 30.f })
	{
		FOptions Options;
		Options.FramesPerSecond = FramesPerSecond;
		// Close enough ahead of the hover for the dive to pass over, then under the hover and off behind it.
		Options.Player = [Lock](float Position, const ABFBossCharacter&) { return Position < Lock ? Ahead(800.f - JumpDistance) : Ahead(-JumpDistance - SprintSpeed * (Position - Lock)); };
		FRun Run;
		if (!PlayDive(*this, Options, Run))
		{
			return false;
		}
		const FString Case = FString::Printf(TEXT("A player who sprints away from under the root at %.0f fps"), FramesPerSecond);
		if (TestEqual(Case + TEXT(": hits"), Run.HitTimes.Num(), 1))
		{
			TestTrue(FString::Printf(TEXT("%s: hit at the strike (%.3f)"), *Case, Run.HitTimes[0]), Run.HitTimes[0] >= ImpactAt && Run.HitTimes[0] <= ImpactAt + 1.f / FramesPerSecond);
			TestTrue(Case + TEXT(": the shockwave is guarded from any side"), Run.GuardedFromAnySide == TArray<bool>{ true });
		}
	}

	// The dragon attacks a player who stands 6 m ahead until the lock. The others come after it, so that they are not in his way.
	const float Root = 600.f - StrikeGap;
	const FVector FarAway(0.f, 20000.f, 0.f);
	// The body comes to these places within 0.03 s after the shockwave starts: before the left forepaw, before its shoulder, before the right forepaw.
	const FVector BeforeBody[] = { Ahead(1150.f, -400.f), Ahead(1200.f, -500.f), Ahead(1300.f, 400.f) };
	// Beside the root, out of the body's reach.
	const FVector Beside = Ahead(Root, 1200.f);
	for (const float FramesPerSecond : { 60.f, 30.f })
	{
		FOptions Options;
		Options.FramesPerSecond = FramesPerSecond;
		Options.Player = [Lock, Root, Place = BeforeBody[0]](float Position, const ABFBossCharacter&) { return Position < Lock ? Ahead(600.f) : Ahead(Root) + Place; };
		for (const FVector& Place : { BeforeBody[1], BeforeBody[2] })
		{
			Options.Others.Add([=](float Position, const ABFBossCharacter&) { return Position < Lock ? FarAway : Ahead(Root) + Place; });
		}
		// One leaves before the strike, the other comes after the shockwave.
		Options.Others.Add([=](float Position, const ABFBossCharacter&) { return Position >= Lock && Position < Impact - 0.05f ? Beside : FarAway; });
		Options.Others.Add([=](float Position, const ABFBossCharacter&) { return Position > Impact + LongestShockwave ? Beside : FarAway; });
		FRun Run;
		if (!PlayDive(*this, Options, Run))
		{
			return false;
		}
		const FPlayerHits* const InShockwave[] = { &Run, &Run.Others[0], &Run.Others[1] };
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(BeforeBody); ++Index)
		{
			TestTrue(FString::Printf(TEXT("The shockwave reaches a player %.0f cm ahead of the root and %.0f cm to its right before the body does at %.0f fps"), BeforeBody[Index].X, BeforeBody[Index].Y, FramesPerSecond),
				InShockwave[Index]->GuardedFromAnySide == TArray<bool>{ true });
		}
		TestEqual(FString::Printf(TEXT("Hits on a player who leaves before the strike at %.0f fps"), FramesPerSecond), Run.Others[2].HitTimes.Num(), 0);
		TestEqual(FString::Printf(TEXT("Hits on a player who comes after the shockwave at %.0f fps"), FramesPerSecond), Run.Others[3].HitTimes.Num(), 0);
	}
	return true;
}

// Spec Q-043, the user's change of 2026-12-24: the forelegs bend beside a player who sprints past them. Short frames keep the pose of the frame close to that of the hit.
bool FBFDragonDiveSlamGapTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonDiveSlamTestData;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	if (!TestNotNull(TEXT("The attack loads"), Attack))
	{
		return false;
	}
	const float Lock = EndStart(*Attack->Montage) + LockAt;
	const FVector FarAway(0.f, 20000.f, 0.f);
	// The body reaches each of these before the shockwave starts, or outside it. The dive passes over whoever stands closer than its
	// shortest way, so those take one dive together.
	struct FCase
	{
		const TCHAR* Name;
		FVector From;
		float SprintYaw;
		// The player goes this far sideways at the lock and stands there.
		float Aside = 0.f;
	};
	const TArray<FCase> Close = {
		{ TEXT("9 m ahead, sprints ahead to the right"), Ahead(900.f), 45.f },
		{ TEXT("12 m ahead, sprints ahead to the left"), Ahead(1200.f), -45.f },
		{ TEXT("12 m ahead, sprints ahead to the right"), Ahead(1200.f), 45.f },
		{ TEXT("15 m ahead, sprints back to the right"), Ahead(1500.f), 135.f },
		{ TEXT("18 m ahead, sprints back to the left"), Ahead(1800.f), -135.f },
		{ TEXT("18 m ahead, sprints back to the right"), Ahead(1800.f), 135.f },
	};
	const TArray<FCase> Far = {
		{ TEXT("36 m ahead, stands 7 m to the left"), Ahead(3600.f), 0.f, -700.f },
		{ TEXT("36 m ahead, stands 6 m to the right"), Ahead(3600.f), 0.f, 600.f },
	};
	for (const TArray<FCase>& Cases : { Close, Far })
	{
		FOptions Options;
		Options.FramesPerSecond = 240.f;
		for (const FCase& Case : Cases)
		{
			const bool bTarget = &Case == &Cases[0];
			const FVector From = Case.From - Ahead(JumpDistance);
			const FVector Sprint = Case.Aside == 0.f ? FRotator(0.f, Case.SprintYaw, 0.f).Vector() * SprintSpeed : FVector::ZeroVector;
			const FPlayerPath Path = [=](float Position, const ABFBossCharacter&)
			{
				return Position < Lock ? (bTarget ? From : FarAway) : From + Ahead(0.f, Case.Aside) + Sprint * (Position - Lock);
			};
			if (bTarget)
			{
				Options.Player = Path;
			}
			else
			{
				Options.Others.Add(Path);
			}
		}
		FRun Run;
		Options.OnFrame = [&Run](float, ABFBossCharacter&)
		{
			return !Run.HitTimes.IsEmpty() && !Run.Others.ContainsByPredicate([](const FPlayerHits& Other) { return Other.HitTimes.IsEmpty(); });
		};
		if (!PlayDive(*this, Options, Run))
		{
			return false;
		}
		for (int32 Index = 0; Index < Cases.Num(); ++Index)
		{
			const FPlayerHits& Hits = Index == 0 ? Run : Run.Others[Index - 1];
			TestTrue(FString::Printf(TEXT("%s: hit by the body"), Cases[Index].Name), Hits.GuardedFromAnySide == TArray<bool>{ false });
			TestTrue(FString::Printf(TEXT("%s: hit at %.3f, %.1f cm from the body"), Cases[Index].Name, Hits.HitTimes.IsEmpty() ? -1.f : Hits.HitTimes[0], Hits.BodyGap), Hits.BodyGap <= WidestGap);
			AddInfo(FString::Printf(TEXT("%s: hit at %.3f, %.1f cm from the body"), Cases[Index].Name, Hits.HitTimes.IsEmpty() ? -1.f : Hits.HitTimes[0], Hits.BodyGap));
		}
	}
	return true;
}

// Spec Q-043 AC6: a player stands a metre inside and a metre outside each edge of the dust, first that of the slide, then that of the shockwave.
bool FBFDragonDiveSlamDustTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonDiveSlamTestData;

	const UClass* CueClass = LoadClass<ABFGameplayCueNotify_Looping>(nullptr, CuePath);
	float SlideHalfWidth = 0.f;
	float SlideToTheLeft = 0.f;
	float Radius = 0.f;
	if (!TestNotNull(TEXT("The cue loads"), CueClass) || !ReadDust(*this, TEXT("User.SlideHalfWidth"), SlideHalfWidth) || !ReadDust(*this, TEXT("User.SlideSide"), SlideToTheLeft)
		|| !ReadDust(*this, TEXT("User.Radius"), Radius))
	{
		return false;
	}
	const ABFGameplayCueNotify_Looping* Cue = CueClass->GetDefaultObject<ABFGameplayCueNotify_Looping>();
	TestTrue(TEXT("The cue places the dust on the root"), Cue->bSetRelativeTransform && Cue->RelativeLocation.IsNearlyZero());
	constexpr float Metre = 100.f;
	constexpr float Root = 600.f - StrikeGap;
	TArray<FVector> Places;
	for (const bool bInside : { true, false })
	{
		const float Outward = bInside ? -Metre : Metre;
		Places.Append({ Ahead(600.f, -SlideToTheLeft - SlideHalfWidth - Outward), Ahead(600.f, -SlideToTheLeft + SlideHalfWidth + Outward),
			Ahead(Root, -Radius - Outward), Ahead(Root, Radius + Outward), Ahead(Root - Radius - Outward) });
	}
	FOptions Options;
	Options.Player = [](float, const ABFBossCharacter&) { return Ahead(600.f); };
	for (const FVector& Place : Places)
	{
		Options.Others.Add([Place](float, const ABFBossCharacter&) { return Place; });
	}
	FRun Run;
	if (!PlayDive(*this, Options, Run))
	{
		return false;
	}
	for (int32 Index = 0; Index < Places.Num(); ++Index)
	{
		TestEqual(FString::Printf(TEXT("Hits on a player %.0f cm ahead of the root at the strike and %.0f cm to the right"), Places[Index].X - Root, Places[Index].Y), Run.Others[Index].HitTimes.Num(),
			Index < Places.Num() / 2 ? 1 : 0);
	}
	return true;
}

// The dust comes on with the first frame past the strike, and the root has moved on by up to a frame of the slide by then.
bool FBFDragonDiveSlamDustPlaceTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonDiveSlamTestData;

	const UClass* CueClass = LoadClass<ABFGameplayCueNotify_Looping>(nullptr, CuePath);
	float DustAhead = 0.f;
	UGameplayCueManager* Manager = UAbilitySystemGlobals::Get().GetGameplayCueManager();
	if (!TestNotNull(TEXT("The cue loads"), CueClass) || !TestNotNull(TEXT("There is a cue manager"), Manager) || !ReadDust(*this, TEXT("User.Ahead"), DustAhead))
	{
		return false;
	}
	const FName StartAheadParameter = CueClass->GetDefaultObject<ABFGameplayCueNotify_Looping>()->StartAheadParameter;
	TestEqual(TEXT("The number that moves the burst of the dust"), StartAheadParameter, FName(TEXT("Ahead")));

	const FGameplayTag CueTag = FGameplayTag::RequestGameplayTag(TEXT("GameplayCue.Dragon.DiveSlam"));
	float FarthestRoot = 0.f;
	for (const float FramesPerSecond : { 24.f, 25.f, 30.f, 50.f, 60.f, 70.f })
	{
		// The tests draw no dust, so a cue with the settings of the dragon's gets the call that the dragon's gets.
		const UBFTestFXComponent* Dust = nullptr;
		TOptional<FVector> Root;
		FVector Middle = FVector::ZeroVector;
		const FDelegateHandle Handle = Manager->OnGameplayCueRouted().AddLambda(
			[&](AActor* Target, FGameplayTag Tag, EGameplayCueEvent::Type Event, const FGameplayCueParameters& CueParameters, EGameplayCueExecutionOptions)
			{
				if (Tag != CueTag || Event != EGameplayCueEvent::WhileActive)
				{
					return;
				}
				ABFTestLoopingCue* Cue = Target->GetWorld()->SpawnActor<ABFTestLoopingCue>();
				UBFTestFXComponent* Effect = NewObject<UBFTestFXComponent>(Target);
				Cue->StartAheadParameter = StartAheadParameter;
				Cue->GetParticles().Add(Effect);
				Cue->Begin(*Target, CueParameters);
				Dust = Effect;
			});
		FOptions Options;
		Options.FramesPerSecond = FramesPerSecond;
		Options.Player = [](float, const ABFBossCharacter&) { return Ahead(600.f, 3000.f); };
		// The dust bursts later in the frame of the cue, when the dragon has moved.
		Options.OnFrame = [&](float, ABFBossCharacter& Dragon)
		{
			if (Dust && !Root)
			{
				Root = Dragon.GetActorLocation();
				Middle = *Root + Dragon.GetActorForwardVector() * Dust->Floats.FindRef(TEXT("User.Ahead"));
			}
			return false;
		};
		FRun Run;
		const bool bPlayed = PlayDive(*this, Options, Run);
		Manager->OnGameplayCueRouted().Remove(Handle);
		if (!bPlayed || !TestTrue(FString::Printf(TEXT("%.0f fps: the dust comes on"), FramesPerSecond), Root.IsSet()))
		{
			return false;
		}
		FarthestRoot = FMath::Max(FarthestRoot, static_cast<float>(FVector::Dist2D(*Root, Run.RootAtImpact)));
		TestTrue(FString::Printf(TEXT("%.0f fps: the dust bursts %.1f cm from the middle of the shockwave, the root is %.1f cm from it"), FramesPerSecond,
			FVector::Dist2D(Middle, Run.RootAtImpact), FVector::Dist2D(*Root, Run.RootAtImpact)), FVector::Dist2D(Middle, Run.RootAtImpact) <= DustPlaceTolerance);
	}
	TestTrue(FString::Printf(TEXT("One of the frames comes late enough to move the root (%.1f cm)"), FarthestRoot), FarthestRoot > 100.f);
	return true;
}

#endif
