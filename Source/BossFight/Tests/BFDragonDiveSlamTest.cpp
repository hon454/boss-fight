#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFBossAttackAbility.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayCueNotify_Looping.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Arena/BFArenaBoundary.h"
#include "Arena/BFArenaBoundaryRules.h"
#include "Arena/BFArenaBoundarySettings.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossCombatSettings.h"
#include "Boss/BFBossDiveRules.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFAttackDefinition.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayCueManager.h"
#include "MotionWarpingComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"
#include "Tests/BFTestGuardedDummy.h"
#include "Tests/BFTestLoopingCue.h"
#include "Tests/BFTestStaminaCheat.h"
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonDiveSlamGuardTest, "BossFight.Dragon.DiveSlam.GuardSides",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonDiveSlamGapTest, "BossFight.Dragon.DiveSlam.BodyHitsOnlyCloseToTheBody",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonDiveSlamDustTest, "BossFight.Dragon.DiveSlam.DustIsAsWideAsTheHit",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonDiveSlamDustPlaceTest, "BossFight.Dragon.DiveSlam.DustBurstsWhereTheShockwaveDoes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonDiveSlamTestData
{
	const TCHAR* const PlayerClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const AttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_DiveSlam.DA_Dragon_Attack_DiveSlam");
	const TCHAR* const BoundarySettingsPath = TEXT("/Game/_BossFight/Maps/DA_Arena_Boundary.DA_Arena_Boundary");
	const TCHAR* const DustPath = TEXT("/Game/_BossFight/Dragon/FX/NS_Dragon_DiveSlamDust.NS_Dragon_DiveSlamDust");
	const TCHAR* const CuePath = TEXT("/Game/_BossFight/Dragon/Cues/GC_Dragon_DiveSlam.GC_Dragon_DiveSlam_C");
	const FName EndSection = TEXT("End");
	constexpr float PlayerHP = 100000.f;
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

	struct FKnight
	{
		// From the way the dragon faces. At 180 the player looks at the hovering dragon.
		float Yaw = 180.f;
		bool bGuards = true;
	};

	struct FOptions
	{
		bool bHang = false;
		float FramesPerSecond = 60.f;
		bool bBoundary = false;
		// The dragon starts here and faces +X.
		FVector Start = FVector::ZeroVector;
		// Where the player stands. Position is the montage's. The bodies do not push the player in these tests.
		TFunction<FVector(float Position, const ABFBossCharacter& Dragon)> Player;
		// True ends the run early.
		TFunction<bool(float Position, ABFBossCharacter& Dragon)> OnFrame;
		// The player's blueprint takes the blow instead of the dummy.
		TOptional<FKnight> Knight;
		// Off: the data asks the player to face the dragon for the shockwave too.
		bool bShockwaveGuardedFromAnySide = true;
	};

	struct FRun
	{
		TArray<float> HitTimes;
		// Whether each hit is guarded from any side, as the shockwave is and the body is not.
		TArray<bool> GuardedFromAnySide;
		float HPLost = 0.f;
		float StaminaLost = 0.f;
		// From the body's surface to the player in the frame of the last hit.
		float BodyGap = 0.f;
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
		float SecondsAtRest = 0.f;
		// The tree pauses for this long at least between the end of an attack and the next one.
		float ShortestPause = 0.f;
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
		Attack->Shockwave.bGuardedFromAnySide &= Options.bShockwaveGuardedFromAnySide;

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
		ABFTestGuardedDummy* Dummy = Options.Knight ? nullptr : World.Spawn<ABFTestGuardedDummy>();
		UClass* KnightClass = Options.Knight ? LoadClass<ABFPlayerCharacter>(nullptr, PlayerClassPath) : nullptr;
		ABFCharacterBase* Player = KnightClass ? World.Get()->SpawnActor<ABFCharacterBase>(KnightClass, FTransform::Identity, Params) : Dummy;
		Params.CustomPreSpawnInitialization = [](AActor* Actor)
		{
			ABFBossCharacter* Boss = CastChecked<ABFBossCharacter>(Actor);
			Boss->AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
			Boss->bStartAIOnBeginPlay = false;
		};
		ABFBossCharacter* Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform(Options.Start), Params);
		UAnimInstance* AnimInstance = Dragon ? Dragon->GetMesh()->GetAnimInstance() : nullptr;
		if (!Test.TestNotNull(TEXT("Player spawns"), Player) || !Test.TestNotNull(TEXT("Dragon spawns with its anim instance"), AnimInstance))
		{
			return false;
		}
		Player->GetCharacterMovement()->GravityScale = 0.f;
		Dragon->GetCharacterMovement()->GravityScale = 0.f;
		UBFAbilitySystemComponent* PlayerASC = CastChecked<UBFAbilitySystemComponent>(Player->GetAbilitySystemComponent());
		const auto Stamina = [PlayerASC]() { return PlayerASC->GetNumericAttribute(UBFPlayerAttributeSet::GetStaminaAttribute()); };
		PlayerASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetMaxHPAttribute(), PlayerHP);
		PlayerASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), PlayerHP);
		// Both stand on the dragon's ground.
		const FVector Ground(0.f, 0.f, Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());

		Player->SetActorLocation(Options.Player(0.f, *Dragon) + Ground);
		OutRun.YawAtStart = Dragon->GetActorRotation().Yaw;
		if (!Test.TestTrue(TEXT("The attack starts"), Dragon->GetCombat()->StartAttack(Player, Attack)))
		{
			return false;
		}
		const UBFBossCombatSettings* Combat = Dragon->GetCombat()->GetSettings();
		OutRun.ShortestPause = Combat->RecoverSeconds - Combat->RecoverDeviationSeconds;
		const float TickSeconds = 1.f / Options.FramesPerSecond;
		const float End = EndStart(*Attack->Montage);
		const auto Turn = [Dragon](float From) { return FMath::Abs(FMath::FindDeltaAngleDegrees(From, static_cast<float>(Dragon->GetActorRotation().Yaw))); };
		float HP = PlayerHP;
		bool bLocked = false;
		for (int32 Frame = 0; Frame < 15 * FMath::RoundToInt32(Options.FramesPerSecond); ++Frame)
		{
			const float Before = AnimInstance->Montage_GetPosition(Attack->Montage);
			Player->SetActorLocation(Options.Player(Before, *Dragon) + Ground);
			if (Options.Knight)
			{
				Player->SetActorRotation(FRotator(0.f, Options.Knight->Yaw, 0.f));
				if (Options.Knight->bGuards && !PlayerASC->HasMatchingGameplayTag(BFGameplayTags::State_Guard))
				{
					PlayerASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Guard);
				}
			}
			const float StaminaBefore = Stamina();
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
				OutRun.PlayerAtLock = Player->GetActorLocation();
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
			OutRun.SecondsAtRest = FVector::Dist2D(RootBefore, Root) < 1.f && Position > End + ImpactAt ? OutRun.SecondsAtRest + TickSeconds : 0.f;
			const float NewHP = PlayerASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
			if (NewHP < HP)
			{
				OutRun.HitTimes.Add(Position - End);
				OutRun.BodyGap = GetBodyGap(*Dragon, *Player);
				OutRun.HPLost += HP - NewHP;
				OutRun.StaminaLost += StaminaBefore - Stamina();
			}
			HP = NewHP;
			if (Dummy)
			{
				OutRun.GuardedFromAnySide = Dummy->GuardedFromAnySide;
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

// Spec Q-043 AC2, AC3, AC4: near and far, with and without the beat in the air, at 60 and 30 fps.
bool FBFDragonDiveSlamReachTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonDiveSlamTestData;

	for (const float FramesPerSecond : { 60.f, 30.f })
	{
		for (const bool bHang : { false, true })
		{
			for (const float FromHover : { 2200.f, 3600.f, 5000.f })
			{
				FOptions Options;
				Options.FramesPerSecond = FramesPerSecond;
				Options.bHang = bHang;
				Options.Player = [FromHover](float, const ABFBossCharacter&) { return Ahead(FromHover - JumpDistance); };
				FRun Run;
				if (!PlayDive(*this, Options, Run))
				{
					return false;
				}
				const FString Case = FString::Printf(TEXT("%.0f cm from the hover, %s, %.0f fps"), FromHover, bHang ? TEXT("a beat in the air") : TEXT("no beat"), FramesPerSecond);
				AddInfo(FString::Printf(TEXT("%s: hit at %.3f, root %.1f cm short, %.2f s at rest"), *Case, Run.HitTimes.IsEmpty() ? -1.f : Run.HitTimes[0], StrikeDistance(Run), Run.SecondsAtRest));
				TestEqual(Case + TEXT(": hits"), Run.HitTimes.Num(), 1);
				TestTrue(Case + TEXT(": the body is guarded facing the dragon"), Run.GuardedFromAnySide == TArray<bool>{ false });
				TestEqual(Case + TEXT(": the root's distance to the player at the strike"), StrikeDistance(Run), StrikeGap, StrikeGapTolerance);
				TestTrue(Case + TEXT(": 1.5 s at least from the stop to the next attack"), Run.SecondsAtRest + Run.ShortestPause >= 1.5f);
			}
		}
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

// Spec Q-043 AC5: the dragon faces straight out and the player stands ever closer to the wall.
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
	const float RingStop = BFArenaBoundaryRules::GetRingInnerDistance(BossRing, Boundary->WallSegments) - CapsuleRadius;
	const float RootLimit = BossRing - Attack->Dive.ArenaMargin + WallStopTolerance;
	TestTrue(FString::Printf(TEXT("The limit tells a planned stop from a stop against the ring (limit %.1f cm, against the ring %.1f cm)"), RootLimit, RingStop), RootLimit < RingStop - RingContactTolerance);

	float FirstHit = -1.f;
	for (const float FromCentre : { 2500.f, 3000.f, 4000.f, 4900.f })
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

	// The body comes to these places within 0.03 s after the shockwave starts: before the left forepaw, before its shoulder, before the right forepaw.
	for (const FVector& Place : { Ahead(1150.f, -400.f), Ahead(1200.f, -500.f), Ahead(1300.f, 400.f) })
	{
		for (const float FramesPerSecond : { 60.f, 30.f })
		{
			FOptions Options;
			Options.FramesPerSecond = FramesPerSecond;
			Options.Player = [Lock, Place](float Position, const ABFBossCharacter&) { return Position < Lock ? Ahead(600.f) : Ahead(600.f - StrikeGap) + Place; };
			FRun Run;
			if (!PlayDive(*this, Options, Run))
			{
				return false;
			}
			TestTrue(FString::Printf(TEXT("The shockwave reaches a player %.0f cm ahead of the root and %.0f cm to its right before the body does at %.0f fps"), Place.X, Place.Y, FramesPerSecond),
				Run.GuardedFromAnySide == TArray<bool>{ true });
		}
	}

	// Beside the root, out of the body's reach.
	const FVector Beside = Ahead(600.f - StrikeGap, 1200.f);
	const FVector Away = Beside + Ahead(0.f, 2000.f);
	for (const bool bLate : { false, true })
	{
		FOptions Options;
		Options.Player = [=](float Position, const ABFBossCharacter&)
		{
			const bool bThere = bLate ? Position > Impact + LongestShockwave : Position < Impact - 0.05f;
			return Position < Lock ? Ahead(600.f) : bThere ? Beside : Away;
		};
		FRun Run;
		if (!PlayDive(*this, Options, Run))
		{
			return false;
		}
		TestEqual(bLate ? TEXT("Hits on a player who comes after the shockwave") : TEXT("Hits on a player who leaves before the strike"), Run.HitTimes.Num(), 0);
	}
	return true;
}

// Spec Q-043, the user's change of 2026-12-24: a guard blocks the shockwave whichever way the player faces, and the body only facing the dragon.
bool FBFDragonDiveSlamGuardTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonDiveSlamTestData;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	if (!TestNotNull(TEXT("The attack loads"), Attack) || !TestNotNull(TEXT("Its hit loads"), Attack->GetHitAttackForWindow(0)))
	{
		return false;
	}
	const float GuardStaminaCost = Attack->GetHitAttackForWindow(0)->GuardStaminaCost;
	const FBFScopedStaminaCostWaive CheatOff{0};
	struct FCase
	{
		const TCHAR* Name;
		float FromHover;
		FKnight Knight;
		bool bBlocked;
		bool bFlagInData = true;
		float FramesPerSecond = 60.f;
		// Where the player goes at the lock, from the root at the strike.
		TOptional<FVector> PlaceAtStrike = {};
	};
	// The first one gives the full damage.
	const FCase Cases[] = {
		{ TEXT("body, does not guard"), 3600.f, { 180.f, false }, false },
		// The dive passes over this player, so the root is where the dragon faced. A blow that asks for the side is not blocked from 100 degrees.
		{ TEXT("shockwave, faces the root"), 800.f, { 0.f, true }, true },
		{ TEXT("shockwave, faces left of it"), 800.f, { -100.f, true }, true },
		{ TEXT("shockwave, faces right of it"), 800.f, { 100.f, true }, true },
		{ TEXT("shockwave, faces away from it"), 800.f, { 180.f, true }, true },
		{ TEXT("shockwave, does not guard"), 800.f, { 180.f, false }, false },
		{ TEXT("shockwave without the flag, faces away from the root"), 800.f, { 180.f, true }, false, false },
		{ TEXT("body, faces the dragon"), 3600.f, { 180.f, true }, true },
		{ TEXT("body, faces away"), 3600.f, { 0.f, true }, false },
		{ TEXT("shockwave just before the forepaw comes, faces away"), 3600.f, { 0.f, true }, true, true, 30.f, Ahead(1150.f, -400.f) },
	};
	const float Lock = EndStart(*Attack->Montage) + LockAt;
	float FullDamage = 0.f;
	for (const FCase& Case : Cases)
	{
		FOptions Options;
		Options.FramesPerSecond = Case.FramesPerSecond;
		Options.Knight = Case.Knight;
		Options.bShockwaveGuardedFromAnySide = Case.bFlagInData;
		Options.Player = [Case, Lock](float Position, const ABFBossCharacter&)
		{
			const FVector From = Ahead(Case.FromHover - JumpDistance);
			return Case.PlaceAtStrike && Position >= Lock ? From - Ahead(StrikeGap) + *Case.PlaceAtStrike : From;
		};
		FRun Run;
		Options.OnFrame = [&Run](float, ABFBossCharacter&) { return !Run.HitTimes.IsEmpty(); };
		if (!PlayDive(*this, Options, Run))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("%s: %d hit at %.3f, HP -%.1f, Stamina -%.1f"), Case.Name, Run.HitTimes.Num(), Run.HitTimes.IsEmpty() ? -1.f : Run.HitTimes[0], Run.HPLost, Run.StaminaLost));
		TestEqual(FString::Printf(TEXT("%s: hits"), Case.Name), Run.HitTimes.Num(), 1);
		TestEqual(FString::Printf(TEXT("%s: Stamina lost"), Case.Name), Run.StaminaLost, Case.bBlocked ? GuardStaminaCost : 0.f, 1.f);
		FullDamage = &Case == Cases ? Run.HPLost : FullDamage;
		TestTrue(FString::Printf(TEXT("%s: HP lost"), Case.Name), Case.bBlocked ? Run.HPLost < 0.5f * FullDamage : Run.HPLost > 0.f && FMath::IsNearlyEqual(Run.HPLost, FullDamage, 1.f));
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
	// The body reaches each of these before the shockwave starts, or outside it.
	struct FCase
	{
		const TCHAR* Name;
		FVector From;
		float SprintYaw;
		// The player goes this far sideways at the lock and stands there.
		float Aside = 0.f;
	};
	const FCase Cases[] = {
		{ TEXT("9 m ahead, sprints ahead to the right"), Ahead(900.f), 45.f },
		{ TEXT("12 m ahead, sprints ahead to the left"), Ahead(1200.f), -45.f },
		{ TEXT("12 m ahead, sprints ahead to the right"), Ahead(1200.f), 45.f },
		{ TEXT("15 m ahead, sprints back to the right"), Ahead(1500.f), 135.f },
		{ TEXT("18 m ahead, sprints back to the left"), Ahead(1800.f), -135.f },
		{ TEXT("18 m ahead, sprints back to the right"), Ahead(1800.f), 135.f },
		{ TEXT("36 m ahead, stands 7 m to the left"), Ahead(3600.f), 0.f, -700.f },
		{ TEXT("36 m ahead, stands 6 m to the right"), Ahead(3600.f), 0.f, 600.f },
	};
	for (const FCase& Case : Cases)
	{
		const FVector From = Case.From - Ahead(JumpDistance);
		const FVector Sprint = Case.Aside == 0.f ? FRotator(0.f, Case.SprintYaw, 0.f).Vector() * SprintSpeed : FVector::ZeroVector;
		FOptions Options;
		Options.FramesPerSecond = 240.f;
		Options.Player = [=](float Position, const ABFBossCharacter&) { return Position < Lock ? From : From + Ahead(0.f, Case.Aside) + Sprint * (Position - Lock); };
		FRun Run;
		Options.OnFrame = [&Run](float, ABFBossCharacter&) { return !Run.HitTimes.IsEmpty(); };
		if (!PlayDive(*this, Options, Run))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("%s: hit by the body"), Case.Name), Run.GuardedFromAnySide == TArray<bool>{ false });
		TestTrue(FString::Printf(TEXT("%s: hit at %.3f, %.1f cm from the body"), Case.Name, Run.HitTimes.IsEmpty() ? -1.f : Run.HitTimes[0], Run.BodyGap), Run.BodyGap <= WidestGap);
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
	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	const float Lock = EndStart(*Attack->Montage) + LockAt;
	constexpr float Metre = 100.f;
	for (const bool bInside : { true, false })
	{
		const float Outward = bInside ? -Metre : Metre;
		const float Root = 600.f - StrikeGap;
		for (const FVector& Place : { Ahead(600.f, -SlideToTheLeft - SlideHalfWidth - Outward), Ahead(600.f, -SlideToTheLeft + SlideHalfWidth + Outward),
			Ahead(Root, -Radius - Outward), Ahead(Root, Radius + Outward), Ahead(Root - Radius - Outward) })
		{
			FOptions Options;
			Options.Player = [Lock, Place](float Position, const ABFBossCharacter&) { return Position < Lock ? Ahead(600.f) : Place; };
			FRun Run;
			if (!PlayDive(*this, Options, Run))
			{
				return false;
			}
			TestEqual(FString::Printf(TEXT("Hits on a player %.0f cm ahead of the root at the strike and %.0f cm to the right"), Place.X - Root, Place.Y), Run.HitTimes.Num(), bInside ? 1 : 0);
		}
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
