#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFTagCooldownEffect.h"
#include "Algo/Find.h"
#include "Animation/AnimBlueprintGeneratedClass.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNode_DeadBlending.h"
#include "Animation/AnimSequence.h"
#include "Arena/BFArenaBoundary.h"
#include "Arena/BFArenaBoundarySettings.h"
#include "Boss/AI/BFBossStateTreeConditions.h"
#include "Boss/AI/BFBossStateTreeTasks.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossCombatSettings.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "Boss/BFBossLocomotionSettings.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StateTreeAIComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffect.h"
#include "StateTree.h"
#include "Tests/BFTestStateTree.h"
#include "Tests/BFTestWorld.h"
#include "UI/BFResultSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonAwakenByDistanceTest, "BossFight.Dragon.AI.AwakensWithinDistance",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonAwakenByDamageTest, "BossFight.Dragon.AI.AwakensWhenDamaged",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonFrontPatternTest, "BossFight.Dragon.AI.FrontPatternThenRecover",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBehindPatternTest, "BossFight.Dragon.AI.BehindPicksTailSwipeDouble",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonLeftClawSwipeTest, "BossFight.Dragon.AI.FrontPicksLeftClawSwipe",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonLeftClawSlamTest, "BossFight.Dragon.AI.FrontPicksLeftClawSlam",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonPatternCooldownTest, "BossFight.Dragon.AI.CooldownBlocksPattern",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonDeathFromAnyStateTest, "BossFight.Dragon.AI.DeathFromAnyState",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonDeathMontageTest, "BossFight.Dragon.AI.DeathPlaysTheWholeClip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonDeathFallTest, "BossFight.Dragon.AI.DeathFallsBeforeVictoryBanner",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonNoTargetTest, "BossFight.Dragon.AI.NoTargetWaits",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonDeadPlayerTest, "BossFight.Dragon.AI.DeadPlayerIsNotAttacked",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonPlayerDiesInAttackTest, "BossFight.Dragon.AI.AttackRunsOutWhenPlayerDies",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonPlayerDiesInMoveTest, "BossFight.Dragon.AI.MovingEndsWhenPlayerDies",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonRetryAfterRestTest, "BossFight.Dragon.AI.RetryAfterRestFightsAgain",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonTurnToAttackTest, "BossFight.Dragon.AI.TurnGoesStraightToAttack",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonNoAttackRoarTest, "BossFight.Dragon.AI.RoarsAfterNoAttack",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonNoAttackRestartTest, "BossFight.Dragon.AI.NoAttackTimeStartsAgain",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonSidePatternTest, "BossFight.Dragon.AI.SidePicksTurningClaw",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonFlameSweepPickTest, "BossFight.Dragon.AI.RightSidePicksFlameSweep",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonTurningClawFacingTest, "BossFight.Dragon.AI.TurningClawEndsFacingThePlayersSide",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonSideNoTurnTest, "BossFight.Dragon.AI.SideAttacksInsteadOfTurning",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBackJumpPickTest, "BossFight.Dragon.AI.FrontAndBellyPickAJumpBack",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBackJumpCooldownTest, "BossFight.Dragon.AI.JumpsBackShareOneCooldown",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBackJumpBlockedTest, "BossFight.Dragon.AI.BlockedBackJumpPicksAnother",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBackJumpRoomTest, "BossFight.Dragon.AI.BackJumpNeedsTheRoomOfItsClip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonDiveSlamPlacesTest, "BossFight.Dragon.AI.DiveSlamHasThePlacesOfBackJumpBreath",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonRushComboRoomTest, "BossFight.Dragon.AI.RushComboNeedsTheRoomOfItsClip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonIntroPendingTest, "BossFight.Dragon.AI.IntroPendingWaitsForTheAwakenEvent",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonAITestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const CombatSettingsPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Combat.DA_Dragon_Combat");
	const TCHAR* const DeathMontagePath = TEXT("/Game/_BossFight/Dragon/Montages/AM_Dragon_Death.AM_Dragon_Death");
	const TCHAR* const DeathClipPath = TEXT("/Game/Fab/UltimateDragonBoss/Animations/AS_Dragon_Death.AS_Dragon_Death");
	const TCHAR* const AnimClassPath = TEXT("/Game/_BossFight/Dragon/ABP_Dragon.ABP_Dragon_C");
	const TCHAR* const ResultSettingsPath = TEXT("/Game/_BossFight/UI/Result/DA_ResultScreen.DA_ResultScreen");
	const TCHAR* const BoundarySettingsPath = TEXT("/Game/_BossFight/Maps/DA_Arena_Boundary.DA_Arena_Boundary");
	const TCHAR* const BackJumpAttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_BackJumpBreath.DA_Dragon_Attack_BackJumpBreath");
	const FName BackJumpFront = TEXT("BackJumpBreath");
	const TCHAR* const DiveSlamAttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_DiveSlam.DA_Dragon_Attack_DiveSlam");
	const TCHAR* const TreePath = TEXT("/Game/_BossFight/Dragon/AI/ST_Dragon.ST_Dragon");
	const FName BackJumpBelly = TEXT("BackJumpBreathBelly");
	const FName DiveSlamFront = TEXT("DiveSlam");
	const FName DiveSlamBelly = TEXT("DiveSlamBelly");
	const FName JumpBack = TEXT("JumpBack");
	const TCHAR* const RushComboAttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_RushCombo.DA_Dragon_Attack_RushCombo");
	const FName RushCombo = TEXT("RushCombo");
	const FName LeapAtTarget = TEXT("LeapAtTarget");
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float PlayerHP = 100000.f;

	struct FDragonAIScene
	{
		ABFBossCharacter* Dragon = nullptr;
		ABFTrainingDummy* Player = nullptr;
		UAbilitySystemComponent* DragonASC = nullptr;
		UStateTreeAIComponent* Tree = nullptr;

		bool IsIn(FName State) const { return Tree->GetActiveStateNames().Contains(State); }
		// The tree picks one of the two attacks of a place at random.
		bool JumpsBackFromFront() const { return IsIn(BackJumpFront) || IsIn(DiveSlamFront); }
		bool JumpsBackFromBelly() const { return IsIn(BackJumpBelly) || IsIn(DiveSlamBelly); }
		bool JumpsBack() const { return JumpsBackFromFront() || JumpsBackFromBelly(); }
		FString States() const { return FString::JoinBy(Tree->GetActiveStateNames(), TEXT("/"), [](FName Name) { return Name.ToString(); }); }
	};

	// A player pawn that stands still at the location.
	bool SpawnPlayer(FAutomationTestBase& Test, FBFTestWorld& World, const FVector& PlayerLocation, FDragonAIScene& Scene)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		APlayerController* PlayerController = World.Spawn<APlayerController>();
		Scene.Player = World.Get()->SpawnActor<ABFTrainingDummy>(ABFTrainingDummy::StaticClass(), FTransform(PlayerLocation), Params);
		if (!Test.TestNotNull(TEXT("Player controller spawns"), PlayerController) || !Test.TestNotNull(TEXT("Player spawns"), Scene.Player))
		{
			return false;
		}
		PlayerController->Possess(Scene.Player);
		Scene.Player->GetCharacterMovement()->GravityScale = 0.f;
		UAbilitySystemComponent* PlayerASC = Scene.Player->GetAbilitySystemComponent();
		PlayerASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetMaxHPAttribute(), PlayerHP);
		PlayerASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), PlayerHP);
		return true;
	}

	// The dragon looks along +X at the origin, with its tree stopped.
	bool SpawnDragon(FAutomationTestBase& Test, FBFTestWorld& World, FDragonAIScene& Scene)
	{
		UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
		if (!Test.TestNotNull(TEXT("Dragon blueprint loads"), DragonClass))
		{
			return false;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.CustomPreSpawnInitialization = [](AActor* Actor)
		{
			ABFBossCharacter* Boss = CastChecked<ABFBossCharacter>(Actor);
			Boss->AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
			Boss->bStartAIOnBeginPlay = false;
		};
		Scene.Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform::Identity, Params);
		Scene.Tree = Scene.Dragon ? Scene.Dragon->GetStateTreeAI() : nullptr;
		if (!Test.TestNotNull(TEXT("Dragon spawns with a boss AI controller"), Scene.Tree))
		{
			return false;
		}
		Scene.Dragon->GetCharacterMovement()->GravityScale = 0.f;
		Scene.DragonASC = Scene.Dragon->GetAbilitySystemComponent();
		return true;
	}

	// The arena's boundary with its centre here. Without a boundary in the world the dragon never jumps back.
	bool SpawnBoundary(FAutomationTestBase& Test, FBFTestWorld& World, const FVector& Center)
	{
		const UBFArenaBoundarySettings* Settings = LoadObject<UBFArenaBoundarySettings>(nullptr, BoundarySettingsPath);
		const FTransform Transform(Center);
		ABFArenaBoundary* Boundary = Settings ? World.Get()->SpawnActorDeferred<ABFArenaBoundary>(ABFArenaBoundary::StaticClass(), Transform, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn) : nullptr;
		if (!Test.TestNotNull(TEXT("The arena boundary spawns"), Boundary))
		{
			return false;
		}
		Boundary->SetSettings(Settings);
		Boundary->FinishSpawning(Transform);
		return true;
	}

	// How far ahead of the dragon the centre of the boundary is when a jump back of this length just has room.
	float CenterAheadForJump(float Jump)
	{
		const UBFArenaBoundarySettings* Settings = LoadObject<UBFArenaBoundarySettings>(nullptr, BoundarySettingsPath);
		return Settings->Radius - Settings->BodyMargin - Jump;
	}

	// The cooldowns that a state sets, as text.
	TArray<FString> DescribeCooldowns(const UStateTree& Tree, const FCompactStateTreeState& State)
	{
		TArray<FString> Cooldowns;
		for (int32 Index = 0; Index < State.TasksNum; ++Index)
		{
			const FConstStructView Node = Tree.GetNode(State.TasksBegin + Index);
			if (const FBFStateTreeTask_SetTagCooldown* Task = Node.GetPtr<const FBFStateTreeTask_SetTagCooldown>())
			{
				const FBFStateTreeSetTagCooldownInstanceData& Values =
					Tree.GetDefaultInstanceData().GetStruct(Task->InstanceTemplateIndex.Get()).Get<const FBFStateTreeSetTagCooldownInstanceData>();
				Cooldowns.Add(FString::Printf(TEXT("%s %.2f s enabled=%d"), *Values.Tag.ToString(), Values.Seconds, Task->bTaskEnabled));
			}
		}
		return Cooldowns;
	}

	void Tick(FBFTestWorld& World)
	{
		++GFrameCounter;
		World.Get()->Tick(LEVELTICK_All, TickSeconds);
	}

	float TickWhileIn(FBFTestWorld& World, const FDragonAIScene& Scene, FName State, float MaxSeconds)
	{
		float Seconds = 0.f;
		while (Scene.IsIn(State) && Seconds < MaxSeconds)
		{
			Tick(World);
			Seconds += TickSeconds;
		}
		return Seconds;
	}

	void SetDragonHP(const FDragonAIScene& Scene, float HP)
	{
		UGameplayEffect* Effect = NewObject<UGameplayEffect>();
		Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
		FGameplayModifierInfo& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = UBFCombatAttributeSet::GetHPAttribute();
		Modifier.ModifierOp = EGameplayModOp::Override;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(HP));
		Scene.DragonASC->ApplyGameplayEffectToSelf(Effect, 1.f, Scene.DragonASC->MakeEffectContext());
	}

	void KillDragon(const FDragonAIScene& Scene)
	{
		SetDragonHP(Scene, 0.f);
	}

	void DamageDragon(const FDragonAIScene& Scene)
	{
		SetDragonHP(Scene, Scene.DragonASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()) - 1.f);
	}

	// Starts the tree, wakes the dragon with damage wherever the player is, and leaves it in Phase1. The rising body pushes a close
	// player away, so the player is put back every frame.
	bool StartAwake(FAutomationTestBase& Test, FBFTestWorld& World, const FDragonAIScene& Scene)
	{
		constexpr float AwakenMaxSeconds = 20.f;
		const FVector PlayerLocation = Scene.Player ? Scene.Player->GetActorLocation() : FVector::ZeroVector;
		Scene.Tree->StartLogic();
		Tick(World);
		DamageDragon(Scene);
		Tick(World);
		for (float Seconds = 0.f; Scene.IsIn(TEXT("Awaken")) && Seconds < AwakenMaxSeconds; Seconds += TickSeconds)
		{
			if (Scene.Player)
			{
				Scene.Player->SetActorLocation(PlayerLocation);
			}
			Tick(World);
		}
		return Test.TestTrue(FString::Printf(TEXT("The dragon is awake in Phase1 (in %s)"), *Scene.States()), Scene.IsIn(TEXT("Phase1")));
	}

	// Longer than the longest pattern cooldown and dwell together (Roar), so a quiet dragon is not just one that is cooling down.
	constexpr float LongWatchSeconds = 40.f;
	constexpr float ShortWatchSeconds = 10.f;

	// The signal UBFDeathAbility gives while the player is dead.
	void SetPlayerDead(const FDragonAIScene& Scene, bool bDead)
	{
		Scene.Player->GetAbilitySystemComponent()->SetLooseGameplayTagCount(BFGameplayTags::State_Dead, bDead ? 1 : 0);
	}

	// The dragon stands in Wait for the whole time: no attack, no walk, no turn.
	void ExpectRests(FAutomationTestBase& Test, FBFTestWorld& World, const FDragonAIScene& Scene, const TCHAR* Case, float WatchSeconds)
	{
		// The last walk or attack pose blends out first.
		constexpr float SettleSeconds = 1.f;
		constexpr float LocationTolerance = 1.f;
		constexpr float YawTolerance = 0.5f;
		TSet<FString> States;
		int32 AttackFrames = 0;
		const auto TickAndRead = [&World, &Scene, &States, &AttackFrames]()
		{
			Tick(World);
			States.Add(Scene.States());
			AttackFrames += Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_Attack) ? 1 : 0;
		};
		for (float Seconds = 0.f; Seconds < SettleSeconds; Seconds += TickSeconds)
		{
			TickAndRead();
		}
		const FVector Location = Scene.Dragon->GetActorLocation();
		const float Yaw = Scene.Dragon->GetActorRotation().Yaw;
		const UAnimInstance* AnimInstance = Scene.Dragon->GetMesh()->GetAnimInstance();
		float MaxTravel = 0.f;
		float MaxYaw = 0.f;
		int32 MontageFrames = 0;
		for (float Seconds = 0.f; Seconds < WatchSeconds; Seconds += TickSeconds)
		{
			TickAndRead();
			MaxTravel = FMath::Max(MaxTravel, static_cast<float>(FVector::Dist(Scene.Dragon->GetActorLocation(), Location)));
			MaxYaw = FMath::Max(MaxYaw, FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, static_cast<float>(Scene.Dragon->GetActorRotation().Yaw))));
			MontageFrames += AnimInstance->IsAnyMontagePlaying() ? 1 : 0;
		}
		Test.TestEqual(FString::Printf(TEXT("%s: the dragon attacks a dead player in no frame"), Case), AttackFrames, 0);
		Test.TestTrue(FString::Printf(TEXT("%s: the dragon only waits (was in %s)"), Case, *FString::Join(States, TEXT(", "))),
			States.Num() == 1 && Scene.IsIn(TEXT("Wait")));
		Test.TestEqual(FString::Printf(TEXT("%s: the dragon plays a montage in no frame"), Case), MontageFrames, 0);
		Test.TestEqual(FString::Printf(TEXT("%s: the dragon stands on the floor"), Case), static_cast<int32>(Scene.Dragon->GetCharacterMovement()->MovementMode.GetValue()), static_cast<int32>(MOVE_Walking));
		Test.TestTrue(FString::Printf(TEXT("%s: the dragon stays in place (moved %.2f cm, turned %.2f degrees)"), Case, MaxTravel, MaxYaw),
			MaxTravel <= LocationTolerance && MaxYaw <= YawTolerance);
	}

	// Spec Q-032 AC3. The longest time without an attack is the user's 8 s and one 90-degree turn (2.58 s) that is under way when they end.
	constexpr float NoAttackSeconds = 8.f;
	constexpr float NoAttackMaxSeconds = 10.7f;
	const FName IdleRoar = TEXT("RoarWhenIdle");

	// A player who stays at the same place of the dragon's body, however it turns and walks.
	void StickPlayer(const FDragonAIScene& Scene, float Distance, float Angle)
	{
		const FRotator Facing(0.f, Scene.Dragon->GetActorRotation().Yaw + Angle, 0.f);
		const FVector Location = Scene.Dragon->GetActorLocation() + Facing.RotateVector(FVector(Distance, 0.f, 0.f));
		Scene.Player->SetActorLocation(FVector(Location.X, Location.Y, Scene.Player->GetActorLocation().Z));
	}

	// Seconds until the dragon attacks, or MaxSeconds.
	float TickStuckUntilAttack(FBFTestWorld& World, const FDragonAIScene& Scene, float Distance, float Angle, float MaxSeconds)
	{
		float Seconds = 0.f;
		while (!Scene.IsIn(TEXT("Attack")) && Seconds < MaxSeconds)
		{
			StickPlayer(Scene, Distance, Angle);
			Tick(World);
			Seconds += TickSeconds;
		}
		return Seconds;
	}

	void ExpectIdleRoar(FAutomationTestBase& Test, const FDragonAIScene& Scene, const FString& Case, float Seconds)
	{
		Test.AddInfo(FString::Printf(TEXT("%s: %.2f s without an attack, then %s"), *Case, Seconds, *Scene.States()));
		Test.TestTrue(FString::Printf(TEXT("%s: the dragon roars (in %s)"), *Case, *Scene.States()), Scene.IsIn(IdleRoar));
		Test.TestTrue(FString::Printf(TEXT("%s: the roar comes after %.1f to %.1f s (%.2f s)"), *Case, NoAttackSeconds, NoAttackMaxSeconds, Seconds),
			Seconds >= NoAttackSeconds - 2.f * TickSeconds && Seconds <= NoAttackMaxSeconds);
	}

	float CooldownRemaining(const FDragonAIScene& Scene, const FGameplayTag& Tag)
	{
		float Longest = 0.f;
		for (const float Remaining : Scene.DragonASC->GetActiveEffectsTimeRemaining(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag))))
		{
			Longest = FMath::Max(Longest, Remaining);
		}
		return Longest;
	}
}

// The distances and angles below come from the pattern table of build_dragon_statetree.py.

bool FBFDragonAwakenByDistanceTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	FBFTestWorld World;
	FDragonAIScene Scene;
	const float AwakenDistance = LoadObject<UBFBossCombatSettings>(nullptr, CombatSettingsPath)->AwakenDistance;
	if (!SpawnPlayer(*this, World, FVector(AwakenDistance + 100.f, 0.f, 0.f), Scene) || !SpawnDragon(*this, World, Scene))
	{
		return false;
	}
	constexpr float WatchSeconds = 6.f;
	Scene.Tree->StartLogic();
	Tick(World);
	const float DormantSeconds = TickWhileIn(World, Scene, TEXT("Dormant"), WatchSeconds);
	TestTrue(FString::Printf(TEXT("A player outside the awaken distance leaves the dragon Dormant (%.2f s, in %s)"), DormantSeconds, *Scene.States()), DormantSeconds >= WatchSeconds);

	Scene.Player->SetActorLocation(FVector(AwakenDistance - 100.f, 0.f, 0.f));
	Tick(World);
	Tick(World);
	TestTrue(FString::Printf(TEXT("A player within the awaken distance wakes the dragon (in %s)"), *Scene.States()), Scene.IsIn(TEXT("Awaken")));
	TestFalse(TEXT("The roar cooldown does not start with the awakening"), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::Cooldown_Dragon_Roar));
	const float AwakenSeconds = TickWhileIn(World, Scene, TEXT("Awaken"), 20.f);
	TestTrue(FString::Printf(TEXT("The awakening ends in Phase1 (%.2f s, in %s)"), AwakenSeconds, *Scene.States()), Scene.IsIn(TEXT("Phase1")));
	TestTrue(TEXT("The finished awakening puts the roar on cooldown"), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::Cooldown_Dragon_Roar));
	Scene.Tree->StopLogic(TEXT("Test end"));
	return true;
}

bool FBFDragonAwakenByDamageTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	FBFTestWorld World;
	FDragonAIScene Scene;
	if (!SpawnPlayer(*this, World, FVector(5000.f, 0.f, 0.f), Scene) || !SpawnDragon(*this, World, Scene))
	{
		return false;
	}
	Scene.Tree->StartLogic();
	Tick(World);
	TestTrue(FString::Printf(TEXT("The dragon starts Dormant (in %s)"), *Scene.States()), Scene.IsIn(TEXT("Dormant")));
	TestFalse(TEXT("A Dormant dragon is not engaged"), Scene.Dragon->GetCombat()->IsEngaged());
	DamageDragon(Scene);
	Tick(World);
	TestTrue(FString::Printf(TEXT("Damage wakes a Dormant dragon (in %s)"), *Scene.States()), Scene.IsIn(TEXT("Awaken")));
	TestTrue(TEXT("An awakening dragon is engaged"), Scene.Dragon->GetCombat()->IsEngaged());
	Scene.Tree->StopLogic(TEXT("Test end"));
	TestFalse(TEXT("A dragon whose tree does not run is not engaged"), Scene.Dragon->GetCombat()->IsEngaged());
	return true;
}

bool FBFDragonIntroPendingTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	FBFTestWorld World;
	FDragonAIScene Scene;
	const float AwakenDistance = LoadObject<UBFBossCombatSettings>(nullptr, CombatSettingsPath)->AwakenDistance;
	if (!SpawnPlayer(*this, World, FVector(AwakenDistance - 100.f, 0.f, 0.f), Scene) || !SpawnDragon(*this, World, Scene))
	{
		return false;
	}
	constexpr float WatchSeconds = 3.f;
	Scene.DragonASC->SetLooseGameplayTagCount(BFGameplayTags::State_IntroPending, 1);
	Scene.Tree->StartLogic();
	Tick(World);
	const float NearSeconds = TickWhileIn(World, Scene, TEXT("Dormant"), WatchSeconds);
	TestTrue(FString::Printf(TEXT("A close player does not wake a dragon that waits for its intro (%.2f s, in %s)"), NearSeconds, *Scene.States()), NearSeconds >= WatchSeconds);
	DamageDragon(Scene);
	const float DamagedSeconds = TickWhileIn(World, Scene, TEXT("Dormant"), WatchSeconds);
	TestTrue(FString::Printf(TEXT("Damage does not wake a dragon that waits for its intro (%.2f s, in %s)"), DamagedSeconds, *Scene.States()), DamagedSeconds >= WatchSeconds);

	Scene.Dragon->RequestAwaken();
	Tick(World);
	TestTrue(FString::Printf(TEXT("The awaken event wakes it, with the tag still on (in %s)"), *Scene.States()),
		Scene.IsIn(TEXT("Awaken")) && Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_IntroPending));
	Scene.Tree->StopLogic(TEXT("Test end"));
	return true;
}

bool FBFDragonFrontPatternTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	FBFTestWorld World;
	FDragonAIScene Scene;
	if (!SpawnPlayer(*this, World, FVector(1000.f, 0.f, 0.f), Scene) || !SpawnDragon(*this, World, Scene))
	{
		return false;
	}
	if (!StartAwake(*this, World, Scene))
	{
		return false;
	}
	const FName FrontPatterns[] = { TEXT("RightClawSwipe"), TEXT("LeftClawSwipe"), TEXT("RightClawAndBiteCombo"), TEXT("RightClawSlam"), TEXT("LeftClawSlam") };
	const FName* Picked = Algo::FindByPredicate(FrontPatterns, [&Scene](FName Pattern) { return Scene.IsIn(Pattern); });
	if (!TestNotNull(FString::Printf(TEXT("A close player in front makes the dragon pick a front pattern (in %s)"), *Scene.States()), Picked))
	{
		return false;
	}
	const FGameplayTag CooldownTag = FGameplayTag::RequestGameplayTag(*FString::Printf(TEXT("Cooldown.Dragon.%s"), *Picked->ToString()));
	TestTrue(TEXT("The pattern state runs the attack ability"), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_Attack));
	TestFalse(TEXT("The cooldown does not start with the attack"), Scene.DragonASC->HasMatchingGameplayTag(CooldownTag));

	const float Seconds = TickWhileIn(World, Scene, *Picked, 10.f);
	TestTrue(FString::Printf(TEXT("The finished %s goes to Recover (in %s after %.2f s)"), *Picked->ToString(), *Scene.States(), Seconds), Scene.IsIn(TEXT("Recover")));
	TestFalse(TEXT("The attack ability has ended"), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_Attack));
	TestTrue(TEXT("The finished pattern is on cooldown"), Scene.DragonASC->HasMatchingGameplayTag(CooldownTag));

	const float RecoverSeconds = TickWhileIn(World, Scene, TEXT("Recover"), 10.f);
	TestTrue(FString::Printf(TEXT("Recover lasts its set time (%.2f s)"), RecoverSeconds), RecoverSeconds > 0.9f && RecoverSeconds < 2.2f);
	TestTrue(FString::Printf(TEXT("Recover goes back to Phase1 (in %s)"), *Scene.States()), Scene.IsIn(TEXT("Phase1")));
	Scene.Tree->StopLogic(TEXT("Test end"));
	return true;
}

bool FBFDragonBehindPatternTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	struct FCase
	{
		float Distance;
		float Angle;
		FName State;
	};
	// Each edge of the pattern's range from both sides. The roar also covers the places within 1500 cm, but it is on cooldown from the
	// awakening. No other pattern covers these places, so outside the range the dragon turns.
	const FName Tail = TEXT("TailSwipeDouble");
	const FName Turn = TEXT("Turn");
	const FCase Cases[] = { { 1400.f, 180.f, Tail }, { 560.f, 180.f, Tail }, { 560.f, 121.f, Tail }, { 560.f, -121.f, Tail }, { 1900.f, 121.f, Tail },
		{ 540.f, 180.f, Turn }, { 1400.f, 119.f, Turn }, { 1400.f, -119.f, Turn }, { 2000.f, 180.f, Turn } };
	for (const FCase& Case : Cases)
	{
		FBFTestWorld World;
		FDragonAIScene Scene;
		const FVector PlayerLocation = FRotator(0.f, Case.Angle, 0.f).RotateVector(FVector(Case.Distance, 0.f, 0.f));
		if (!SpawnPlayer(*this, World, PlayerLocation, Scene) || !SpawnDragon(*this, World, Scene) || !StartAwake(*this, World, Scene))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("A player %.0f cm away at %.0f degrees puts the dragon in %s (in %s)"), Case.Distance, Case.Angle, *Case.State.ToString(), *Scene.States()),
			Scene.IsIn(Case.State));
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

// Spec Q-035 AC1: each edge of the turning claws' range from both sides, on both sides of the dragon. The other side's claw is free the
// whole time, so a wrong sign would pick it. The tail swipe shares 120-135 degrees and is blocked.
bool FBFDragonSidePatternTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	struct FCase
	{
		float Distance;
		// From the dragon's facing toward the side under test.
		float Angle;
		bool bClaw;
		bool bOwnClawBlocked = false;
	};
	const FCase BothSides[] = {
		{ 800.f, 90.f, true }, { 990.f, 76.f, true }, { 990.f, 134.f, true }, { 810.f, 134.f, true }, { 710.f, 76.f, true }, { 710.f, 129.f, true },
		{ 1010.f, 90.f, false }, { 900.f, 74.f, false }, { 900.f, 136.f, false }, { 790.f, 131.f, false }, { 690.f, 129.f, false }, { 590.f, 90.f, false }, { 800.f, 90.f, false, true }
	};
	// The closer distances differ with the paw: the body pushes a player on the right further.
	const FCase LeftOnly[] = { { 610.f, 81.f, true }, { 610.f, 109.f, true }, { 690.f, 79.f, false }, { 690.f, 111.f, false } };
	const FCase RightOnly[] = { { 690.f, 90.f, false } };
	constexpr float BlockSeconds = 60.f;
	for (const float Side : { -1.f, 1.f })
	{
		const FName Claw = Side < 0.f ? TEXT("TurnLeftClawSwipe") : TEXT("TurnRightClawSwipe");
		TArray<FCase> Cases(BothSides, UE_ARRAY_COUNT(BothSides));
		Cases.Append(Side < 0.f ? TArray<FCase>(LeftOnly, UE_ARRAY_COUNT(LeftOnly)) : TArray<FCase>(RightOnly, UE_ARRAY_COUNT(RightOnly)));
		for (const FCase& Case : Cases)
		{
			FBFTestWorld World;
			FDragonAIScene Scene;
			const float Angle = Side * Case.Angle;
			const FVector PlayerLocation = FRotator(0.f, Angle, 0.f).RotateVector(FVector(Case.Distance, 0.f, 0.f));
			if (!SpawnPlayer(*this, World, PlayerLocation, Scene) || !SpawnDragon(*this, World, Scene))
			{
				return false;
			}
			UBFTagCooldownEffect::Apply(*Scene.DragonASC, BFGameplayTags::Cooldown_Dragon_TailSwipeDouble, BlockSeconds);
			if (Case.bOwnClawBlocked)
			{
				UBFTagCooldownEffect::Apply(*Scene.DragonASC, Side < 0.f ? BFGameplayTags::Cooldown_Dragon_TurnLeftClawSwipe : BFGameplayTags::Cooldown_Dragon_TurnRightClawSwipe, BlockSeconds);
			}
			if (!StartAwake(*this, World, Scene))
			{
				return false;
			}
			const FName Expected = Case.bClaw ? Claw : FName(TEXT("Turn"));
			TestTrue(FString::Printf(TEXT("A player %.0f cm away at %.0f degrees%s puts the dragon in %s (in %s)"), Case.Distance, Angle,
				Case.bOwnClawBlocked ? TEXT(" with that side's claw on cooldown") : TEXT(""), *Expected.ToString(), *Scene.States()), Scene.IsIn(Expected));
			Scene.Tree->StopLogic(TEXT("Test end"));
		}
	}
	return true;
}

bool FBFDragonFlameSweepPickTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	struct FCase
	{
		float Distance;
		// From the dragon's facing; positive is its right.
		float Angle;
		bool bPicked;
		bool bOnCooldown = false;
	};
	const FCase Cases[] = {
		{ 1610.f, 31.f, true }, { 1610.f, 74.f, true }, { 2190.f, 31.f, true }, { 2190.f, 74.f, true }, { 1900.f, 52.f, true },
		{ 1590.f, 52.f, false }, { 2210.f, 52.f, false }, { 1900.f, 29.f, false }, { 1900.f, 76.f, false },
		{ 1900.f, 0.f, false }, { 1900.f, -31.f, false }, { 1900.f, -52.f, false }, { 1900.f, -74.f, false },
		{ 1900.f, 52.f, false, true }
	};
	const FName FlameSweep = TEXT("FlameSweep");
	constexpr float BlockSeconds = 60.f;
	for (const FCase& Case : Cases)
	{
		FBFTestWorld World;
		FDragonAIScene Scene;
		const FVector PlayerLocation = FRotator(0.f, Case.Angle, 0.f).RotateVector(FVector(Case.Distance, 0.f, 0.f));
		if (!SpawnPlayer(*this, World, PlayerLocation, Scene) || !SpawnDragon(*this, World, Scene))
		{
			return false;
		}
		// The other patterns that reach this far.
		UBFTagCooldownEffect::Apply(*Scene.DragonASC, BFGameplayTags::Cooldown_Dragon_LineBreath, BlockSeconds);
		UBFTagCooldownEffect::Apply(*Scene.DragonASC, BFGameplayTags::Cooldown_Dragon_RearingFireballs, BlockSeconds);
		if (Case.bOnCooldown)
		{
			UBFTagCooldownEffect::Apply(*Scene.DragonASC, BFGameplayTags::Cooldown_Dragon_FlameSweep, BlockSeconds);
		}
		if (!StartAwake(*this, World, Scene))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("A player %.0f cm away at %.0f degrees%s starts FlameSweep (in %s)"), Case.Distance, Case.Angle,
			Case.bOnCooldown ? TEXT(" with it on cooldown") : TEXT(""), *Scene.States()), Scene.IsIn(FlameSweep), Case.bPicked);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

// Spec Q-040 AC1: each edge of the two ranges from both sides. The slams share 700-950 cm in front and are blocked. So are the claws that
// share 960 cm in front: the dragon would take one of them most of the time and hide a jump that reaches too far.
bool FBFDragonBackJumpPickTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	enum class EPlace : uint8
	{
		None,
		Front,
		Belly
	};
	struct FCase
	{
		float Distance;
		float Angle;
		EPlace Place;
	};
	using enum EPlace;
	const FCase Cases[] = {
		{ 100.f, 0.f, Front }, { 940.f, 0.f, Front }, { 940.f, 59.f, Front }, { 940.f, -59.f, Front }, { 390.f, 59.f, Front },
		{ 960.f, 0.f, None }, { 960.f, 59.f, None }, { 500.f, 61.f, None }, { 500.f, -61.f, None },
		{ 390.f, 61.f, Belly }, { 390.f, -61.f, Belly }, { 390.f, 90.f, Belly }, { 390.f, -90.f, Belly }, { 390.f, 180.f, Belly },
		{ 410.f, 90.f, None }, { 410.f, 180.f, None }
	};
	constexpr float BlockSeconds = 60.f;
	for (const FCase& Case : Cases)
	{
		FBFTestWorld World;
		FDragonAIScene Scene;
		const FVector PlayerLocation = FRotator(0.f, Case.Angle, 0.f).RotateVector(FVector(Case.Distance, 0.f, 0.f));
		if (!SpawnBoundary(*this, World, FVector::ZeroVector) || !SpawnPlayer(*this, World, PlayerLocation, Scene) || !SpawnDragon(*this, World, Scene))
		{
			return false;
		}
		for (const FGameplayTag Tag : { FGameplayTag(BFGameplayTags::Cooldown_Dragon_RightClawSlam), FGameplayTag(BFGameplayTags::Cooldown_Dragon_LeftClawSlam),
			FGameplayTag(BFGameplayTags::Cooldown_Dragon_RightClawSwipe), FGameplayTag(BFGameplayTags::Cooldown_Dragon_LeftClawSwipe),
			FGameplayTag(BFGameplayTags::Cooldown_Dragon_RightClawAndBiteCombo) })
		{
			UBFTagCooldownEffect::Apply(*Scene.DragonASC, Tag, BlockSeconds);
		}
		if (!StartAwake(*this, World, Scene))
		{
			return false;
		}
		const EPlace Picked = Scene.JumpsBackFromFront() ? Front : Scene.JumpsBackFromBelly() ? Belly : None;
		TestTrue(FString::Printf(TEXT("The jump back for a player %.0f cm away at %.0f degrees (in %s)"), Case.Distance, Case.Angle, *Scene.States()), Picked == Case.Place);
		TestEqual(TEXT("A picked jump runs its attack"), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_Attack) && Picked != None, Picked != None);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

bool FBFDragonRushComboRoomTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;
	using namespace BFTestStateTree;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, RushComboAttackPath);
	const UStateTree* Tree = LoadObject<UStateTree>(nullptr, TreePath);
	if (!TestNotNull(TEXT("The attack loads"), Attack) || !TestNotNull(TEXT("The attack has a montage"), Attack->Montage.Get()) || !TestNotNull(TEXT("The tree loads"), Tree))
	{
		return false;
	}
	// The clip comes back before it ends, so its end does not tell how much room it needs.
	float Farthest = 0.f;
	for (float Time = 0.f; Time <= Attack->Montage->GetPlayLength(); Time += 1.f / 120.f)
	{
		// The mesh looks along its Y.
		Farthest = FMath::Max(Farthest, static_cast<float>(Attack->Montage->ExtractRootMotionFromTrackRange(0.f, Time, FAnimExtractContext()).GetTranslation().Y));
	}
	AddInfo(FString::Printf(TEXT("The clip goes %.1f cm ahead"), Farthest));
	const FCompactStateTreeState* State = FindState(*Tree, LeapAtTarget, RushCombo);
	if (!TestTrue(TEXT("RushCombo tests its room and nothing else"), State && State->EnterConditionsNum == 1))
	{
		return false;
	}
	const FBFStateTreeCanReachInArenaInstanceData* Room = GetEnterCondition(*Tree, *State, 0).Values.GetPtr<const FBFStateTreeCanReachInArenaInstanceData>();
	if (!TestNotNull(TEXT("RushCombo tests the arena's boundary"), Room))
	{
		return false;
	}
	TestEqual(TEXT("RushCombo tests the farthest place of its clip"), Room->Distance, Farthest, 5.f);

	// The dragon turns to the player before it leaps, so only the player's direction counts, not the way the dragon looks.
	constexpr float PlayerDistance = 2850.f;
	constexpr float PlayerAngle = 25.f;
	constexpr float BlockSeconds = 60.f;
	constexpr float Tolerance = 25.f;
	for (const float Side : { 1.f, -1.f })
	{
		for (const bool bRoom : { true, false })
		{
			FBFTestWorld World;
			FDragonAIScene Scene;
			const FVector Way = FRotator(0.f, Side * PlayerAngle, 0.f).Vector();
			// The boundary's centre is behind the dragon on the player's line: this line has the least room of all directions.
			const FVector Center = -Way * CenterAheadForJump(Room->Distance + (bRoom ? Tolerance : -Tolerance));
			if (!SpawnBoundary(*this, World, Center) || !SpawnPlayer(*this, World, Way * PlayerDistance, Scene) || !SpawnDragon(*this, World, Scene))
			{
				return false;
			}
			// The other patterns that reach this far.
			UBFTagCooldownEffect::Apply(*Scene.DragonASC, BFGameplayTags::Cooldown_Dragon_LineBreath, BlockSeconds);
			UBFTagCooldownEffect::Apply(*Scene.DragonASC, BFGameplayTags::Cooldown_Dragon_RearingFireballs, BlockSeconds);
			if (!StartAwake(*this, World, Scene))
			{
				return false;
			}
			TestEqual(FString::Printf(TEXT("A leap at a player at %.0f degrees that ends %.0f cm %s the edge (in %s)"), Side * PlayerAngle, Tolerance, bRoom ? TEXT("inside") : TEXT("outside"),
				*Scene.States()), Scene.IsIn(RushCombo), bRoom);
			Scene.Tree->StopLogic(TEXT("Test end"));
		}
	}
	return true;
}

// Spec Q-043 AC1: nothing about a place tells which of the two attacks comes.
bool FBFDragonDiveSlamPlacesTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;
	using namespace BFTestStateTree;

	const UStateTree* Tree = LoadObject<UStateTree>(nullptr, TreePath);
	if (!TestNotNull(TEXT("The tree loads"), Tree))
	{
		return false;
	}
	for (const TPair<FName, FName>& Pair : { TPair<FName, FName>(DiveSlamFront, BackJumpFront), TPair<FName, FName>(DiveSlamBelly, BackJumpBelly) })
	{
		const FCompactStateTreeState* Dive = FindState(*Tree, Pair.Key);
		const FCompactStateTreeState* Fire = FindState(*Tree, Pair.Value);
		if (!TestTrue(FString::Printf(TEXT("%s and %s are in the tree"), *Pair.Key.ToString(), *Pair.Value.ToString()), Dive && Fire))
		{
			continue;
		}
		const TArray<FString> DiveConditions = DescribeEnterConditions(*Tree, *Dive);
		TestTrue(TEXT("The place has conditions"), DiveConditions.Num() >= 3);
		TestEqual(FString::Printf(TEXT("%s has the conditions of %s"), *Pair.Key.ToString(), *Pair.Value.ToString()), FString::Join(DiveConditions, TEXT("\n")),
			FString::Join(DescribeEnterConditions(*Tree, *Fire), TEXT("\n")));
	}
	return true;
}

// Spec Q-040 AC1, Q-043 AC1: after any jump back all of them wait 15 s, also for a player who changes places between them.
bool FBFDragonBackJumpCooldownTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;
	using namespace BFTestStateTree;

	constexpr float Cooldown = 15.f;
	constexpr float BlockSeconds = 120.f;
	constexpr float PlaceSeconds = 1.f;
	constexpr float LateSeconds = 4.f;

	// The runs below may never start with a dive, so what each jump sets is read from the tree.
	const UStateTree* Tree = LoadObject<UStateTree>(nullptr, TreePath);
	if (!TestNotNull(TEXT("The tree loads"), Tree))
	{
		return false;
	}
	const FString Shared = FString::Printf(TEXT("%s %.2f s enabled=1"), *BFGameplayTags::Cooldown_Dragon_BackJump.GetTag().ToString(), Cooldown);
	TArray<FString> FireCooldowns;
	for (const FName Place : { BackJumpFront, BackJumpBelly, DiveSlamFront, DiveSlamBelly })
	{
		const FCompactStateTreeState* Jump = FindState(*Tree, JumpBack, Place);
		if (!TestTrue(FString::Printf(TEXT("%s has a jump"), *Place.ToString()), Jump != nullptr))
		{
			continue;
		}
		const TArray<FString> Cooldowns = DescribeCooldowns(*Tree, *Jump);
		if (Place == BackJumpFront)
		{
			FireCooldowns = Cooldowns;
			TestTrue(FString::Printf(TEXT("The jump sets the shared cooldown (%s)"), *FString::Join(Cooldowns, TEXT(", "))), Cooldowns.Contains(Shared));
		}
		TestEqual(FString::Printf(TEXT("The cooldowns that the jump of %s sets"), *Place.ToString()), FString::Join(Cooldowns, TEXT(", ")), FString::Join(FireCooldowns, TEXT(", ")));
	}

	for (const bool bFrontFirst : { true, false })
	{
		const FVector Front(600.f, 0.f, 0.f);
		const FVector Belly(-300.f, 0.f, 0.f);
		const FVector First = bFrontFirst ? Front : Belly;
		const FVector Second = bFrontFirst ? Belly : Front;
		FBFTestWorld World;
		FDragonAIScene Scene;
		if (!SpawnBoundary(*this, World, FVector::ZeroVector) || !SpawnPlayer(*this, World, First, Scene) || !SpawnDragon(*this, World, Scene))
		{
			return false;
		}
		// The roar that ends a time without attacks would run while the cooldown ends.
		UBFTagCooldownEffect::Apply(*Scene.DragonASC, BFGameplayTags::Cooldown_Dragon_NoAttack, BlockSeconds);
		UBFTagCooldownEffect::Apply(*Scene.DragonASC, BFGameplayTags::Cooldown_Dragon_Roar, BlockSeconds);
		if (!StartAwake(*this, World, Scene))
		{
			return false;
		}
		if (!TestTrue(FString::Printf(TEXT("The dragon jumps back first (in %s)"), *Scene.States()), bFrontFirst ? Scene.JumpsBackFromFront() : Scene.JumpsBackFromBelly()))
		{
			return false;
		}
		const FString FirstStates = Scene.States();
		TestFalse(TEXT("The cooldown does not start with the attack"), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::Cooldown_Dragon_BackJump));
		const float JumpSeconds = TickWhileIn(World, Scene, JumpBack, 10.f);
		TestTrue(FString::Printf(TEXT("The finished jump goes to Recover (in %s after %.2f s)"), *Scene.States(), JumpSeconds), Scene.IsIn(TEXT("Recover")));

		// Back at the middle every frame, so there is always room behind.
		float Seconds = 0.f;
		while (!Scene.JumpsBack() && Seconds < Cooldown + LateSeconds)
		{
			const bool bSecondPlace = FMath::Fmod(Seconds, 2.f * PlaceSeconds) < PlaceSeconds;
			Scene.Dragon->SetActorLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
			Scene.Player->SetActorLocation(bSecondPlace ? Second : First);
			Tick(World);
			Seconds += TickSeconds;
		}
		AddInfo(FString::Printf(TEXT("%s first: the next jump came %.2f s after the first one ended (in %s)"), *FirstStates, Seconds, *Scene.States()));
		TestTrue(FString::Printf(TEXT("No jump for 15 s, then one again (%.2f s, in %s)"), Seconds, *Scene.States()), Seconds >= Cooldown - 2.f * TickSeconds && Seconds < Cooldown + LateSeconds);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

// Spec Q-040 AC2: with no room behind, the dragon does something else.
bool FBFDragonBackJumpBlockedTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	struct FCase
	{
		FVector Player;
		// Any one of these.
		TArray<FName> States;
	};
	const FCase Cases[] = {
		{ FVector(800.f, 0.f, 0.f), { TEXT("RightClawSlam"), TEXT("LeftClawSlam") } },
		{ FVector(-300.f, 0.f, 0.f), { TEXT("Turn") } }
	};
	constexpr float JumpDistance = 2450.f;
	constexpr float Outside = 200.f;
	for (const FCase& Case : Cases)
	{
		FBFTestWorld World;
		FDragonAIScene Scene;
		if (!SpawnBoundary(*this, World, FVector(CenterAheadForJump(JumpDistance - Outside), 0.f, 0.f)) || !SpawnPlayer(*this, World, Case.Player, Scene) || !SpawnDragon(*this, World, Scene)
			|| !StartAwake(*this, World, Scene))
		{
			return false;
		}
		const bool bExpected = Case.States.ContainsByPredicate([&Scene](FName State) { return Scene.IsIn(State); });
		TestTrue(FString::Printf(TEXT("With no room behind, a player at %s gets another action (in %s)"), *Case.Player.ToCompactString(), *Scene.States()), bExpected);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

// Spec Q-040 AC2: the distance the tree checks is the distance the clip goes. If one changes without the other, one side of the edge fails.
bool FBFDragonBackJumpRoomTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;
	using namespace BFTestStateTree;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, BackJumpAttackPath);
	const UBFBossAttackDefinition* Dive = LoadObject<UBFBossAttackDefinition>(nullptr, DiveSlamAttackPath);
	const UStateTree* Tree = LoadObject<UStateTree>(nullptr, TreePath);
	if (!TestNotNull(TEXT("The attack loads"), Attack) || !TestNotNull(TEXT("The attack has a montage"), Attack->Montage.Get()) || !TestNotNull(TEXT("The dive loads"), Dive)
		|| !TestNotNull(TEXT("The dive has a montage"), Dive->Montage.Get()) || !TestNotNull(TEXT("The tree loads"), Tree))
	{
		return false;
	}
	// The dive's edge has no room for a test in the world: where the dive has room the fire has it too, and the tree picks one at random.
	const FVector DiveTravel = Dive->Montage->ExtractRootMotionFromTrackRange(0.f, Dive->Montage->GetAnimCompositeSection(Dive->Montage->GetSectionIndex(TEXT("End"))).GetTime(),
		FAnimExtractContext()).GetTranslation();
	for (const FName Pattern : { DiveSlamFront, DiveSlamBelly })
	{
		const FCompactStateTreeState* State = FindState(*Tree, JumpBack, Pattern);
		if (!TestTrue(FString::Printf(TEXT("%s tests its room and nothing else"), *Pattern.ToString()), State && State->EnterConditionsNum == 1))
		{
			continue;
		}
		if (const FBFStateTreeCanReachInArenaInstanceData* Room = GetEnterCondition(*Tree, *State, 0).Values.GetPtr<const FBFStateTreeCanReachInArenaInstanceData>();
			TestNotNull(FString::Printf(TEXT("%s tests the arena's boundary"), *Pattern.ToString()), Room))
		{
			TestEqual(FString::Printf(TEXT("%s tests the way that the clip goes before the dive"), *Pattern.ToString()), Room->Distance, static_cast<float>(DiveTravel.Size2D()), 1.f);
			TestEqual(FString::Printf(TEXT("%s tests the way behind"), *Pattern.ToString()), Room->Direction, 180.f);
		}
	}
	const FVector Travel = Attack->Montage->ExtractRootMotionFromTrackRange(0.f, Attack->Montage->GetPlayLength(), FAnimExtractContext()).GetTranslation();
	const float Jump = Travel.Size2D();
	AddInfo(FString::Printf(TEXT("The clip goes %.1f cm"), Jump));
	constexpr float Tolerance = 25.f;
	for (const bool bRoom : { true, false })
	{
		for (const FVector& PlayerLocation : { FVector(600.f, 0.f, 0.f), FVector(-300.f, 0.f, 0.f) })
		{
			FBFTestWorld World;
			FDragonAIScene Scene;
			const float CenterAhead = CenterAheadForJump(Jump + (bRoom ? Tolerance : -Tolerance));
			if (!SpawnBoundary(*this, World, FVector(CenterAhead, 0.f, 0.f)) || !SpawnPlayer(*this, World, PlayerLocation, Scene) || !SpawnDragon(*this, World, Scene) || !StartAwake(*this, World, Scene))
			{
				return false;
			}
			TestEqual(FString::Printf(TEXT("A jump that lands %.0f cm %s the edge, player at %s (in %s)"), Tolerance, bRoom ? TEXT("inside") : TEXT("outside"), *PlayerLocation.ToCompactString(), *Scene.States()),
				Scene.JumpsBack(), bRoom);
			Scene.Tree->StopLogic(TEXT("Test end"));
		}
	}
	return true;
}

// Spec Q-035 AC2: the clip's 135 degrees become the dragon's facing, and neither the end of the montage nor Recover moves it back.
bool FBFDragonTurningClawFacingTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	constexpr float ClipTurn = 135.f;
	constexpr float YawTolerance = 0.5f;
	// The clip's fastest turn is 250 degrees a second (measured in the FBX), 4.2 degrees in a tick.
	constexpr float MaxTickTurn = 5.f;
	for (const float Side : { -1.f, 1.f })
	{
		const FName Claw = Side < 0.f ? TEXT("TurnLeftClawSwipe") : TEXT("TurnRightClawSwipe");
		FBFTestWorld World;
		FDragonAIScene Scene;
		if (!SpawnPlayer(*this, World, FVector(0.f, Side * 800.f, 0.f), Scene) || !SpawnDragon(*this, World, Scene) || !World.StandOnFloor(*Scene.Dragon) || !StartAwake(*this, World, Scene))
		{
			return false;
		}
		if (!TestTrue(FString::Printf(TEXT("The dragon picks %s (in %s)"), *Claw.ToString(), *Scene.States()), Scene.IsIn(Claw)))
		{
			return false;
		}
		const float StartYaw = Scene.Dragon->GetActorRotation().Yaw;
		const float StartHP = Scene.Player->GetAbilitySystemComponent()->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
		float Turned = 0.f;
		float LastYaw = StartYaw;
		float LargestStep = 0.f;
		const auto TickAndTurn = [&]()
		{
			Tick(World);
			const float Yaw = Scene.Dragon->GetActorRotation().Yaw;
			const float Step = Side * FMath::FindDeltaAngleDegrees(LastYaw, Yaw);
			Turned += Step;
			LargestStep = FMath::Max(LargestStep, FMath::Abs(Step));
			LastYaw = Yaw;
		};
		float ClawSeconds = 0.f;
		while (Scene.IsIn(Claw) && ClawSeconds < 10.f)
		{
			TickAndTurn();
			ClawSeconds += TickSeconds;
		}
		const float EndTurned = Turned;
		TestTrue(FString::Printf(TEXT("%s goes to Recover (in %s after %.2f s)"), *Claw.ToString(), *Scene.States(), ClawSeconds), Scene.IsIn(TEXT("Recover")));
		TestTrue(FString::Printf(TEXT("%s is on cooldown"), *Claw.ToString()), Scene.DragonASC->HasMatchingGameplayTag(Side < 0.f ? BFGameplayTags::Cooldown_Dragon_TurnLeftClawSwipe : BFGameplayTags::Cooldown_Dragon_TurnRightClawSwipe));
		TestTrue(FString::Printf(TEXT("%s turns the dragon %.0f degrees toward the player's side (%.2f)"), *Claw.ToString(), ClipTurn, EndTurned), FMath::Abs(EndTurned - ClipTurn) <= YawTolerance);
		TestTrue(FString::Printf(TEXT("%s hits the player who stands still"), *Claw.ToString()), Scene.Player->GetAbilitySystemComponent()->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()) < StartHP);
		float RecoverDrift = 0.f;
		float RecoverSeconds = 0.f;
		while (Scene.IsIn(TEXT("Recover")) && RecoverSeconds < 10.f)
		{
			TickAndTurn();
			RecoverSeconds += TickSeconds;
			// The tick that leaves Recover may start the next turn.
			if (Scene.IsIn(TEXT("Recover")))
			{
				RecoverDrift = FMath::Max(RecoverDrift, FMath::Abs(Turned - EndTurned));
			}
		}
		TestFalse(FString::Printf(TEXT("Recover ends (in %s after %.2f s)"), *Scene.States(), RecoverSeconds), Scene.IsIn(TEXT("Recover")));
		TestTrue(FString::Printf(TEXT("The dragon keeps the facing through Recover (moved %.3f degrees)"), RecoverDrift), RecoverDrift <= YawTolerance);
		TestTrue(FString::Printf(TEXT("No tick jumps (largest step %.2f degrees)"), LargestStep), LargestStep <= MaxTickTurn);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

// Spec Q-035 AC3: a player who stays 8 m away at 90 degrees is attacked, and the dragon never turns in place.
bool FBFDragonSideNoTurnTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	constexpr float WatchSeconds = 30.f;
	// The claw and the longest Recover take 7.4 s, so 30 s hold at least four attacks.
	constexpr int32 MinAttacks = 4;
	for (const float Side : { -1.f, 1.f })
	{
		const FName Claw = Side < 0.f ? TEXT("TurnLeftClawSwipe") : TEXT("TurnRightClawSwipe");
		const FName OtherClaw = Side < 0.f ? TEXT("TurnRightClawSwipe") : TEXT("TurnLeftClawSwipe");
		FBFTestWorld World;
		FDragonAIScene Scene;
		if (!SpawnPlayer(*this, World, FVector(0.f, Side * 800.f, 0.f), Scene) || !SpawnDragon(*this, World, Scene) || !World.StandOnFloor(*Scene.Dragon) || !StartAwake(*this, World, Scene))
		{
			return false;
		}
		int32 TurnFrames = 0;
		int32 OtherClawFrames = 0;
		int32 Claws = 0;
		int32 Attacks = 0;
		bool bWasClaw = false;
		bool bWasAttack = false;
		for (float Seconds = 0.f; Seconds < WatchSeconds; Seconds += TickSeconds)
		{
			TurnFrames += Scene.IsIn(TEXT("Turn")) ? 1 : 0;
			OtherClawFrames += Scene.IsIn(OtherClaw) ? 1 : 0;
			Claws += Scene.IsIn(Claw) && !bWasClaw ? 1 : 0;
			Attacks += Scene.IsIn(TEXT("Attack")) && !bWasAttack ? 1 : 0;
			bWasClaw = Scene.IsIn(Claw);
			bWasAttack = Scene.IsIn(TEXT("Attack"));
			StickPlayer(Scene, 800.f, Side * 90.f);
			Tick(World);
		}
		TestEqual(FString::Printf(TEXT("%s side: frames in Turn"), Side < 0.f ? TEXT("Left") : TEXT("Right")), TurnFrames, 0);
		TestEqual(FString::Printf(TEXT("%s side: frames in the other side's claw"), Side < 0.f ? TEXT("Left") : TEXT("Right")), OtherClawFrames, 0);
		TestTrue(FString::Printf(TEXT("The dragon keeps attacking (%d attacks, %d of them %s, in %.0f s)"), Attacks, Claws, *Claw.ToString(), WatchSeconds), Attacks >= MinAttacks && Claws >= MinAttacks - 1);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

bool FBFDragonLeftClawSwipeTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	// The left swipe shares 950-1250 cm in front with the right swipe and the combo. With those two on cooldown it is the only
	// pattern there, so the tree must reach it and run it to Recover with its own cooldown.
	const FName Left = TEXT("LeftClawSwipe");
	FBFTestWorld World;
	FDragonAIScene Scene;
	if (!SpawnPlayer(*this, World, FVector(1100.f, 0.f, 0.f), Scene) || !SpawnDragon(*this, World, Scene))
	{
		return false;
	}
	constexpr float BlockSeconds = 60.f;
	UBFTagCooldownEffect::Apply(*Scene.DragonASC, BFGameplayTags::Cooldown_Dragon_RightClawSwipe, BlockSeconds);
	UBFTagCooldownEffect::Apply(*Scene.DragonASC, BFGameplayTags::Cooldown_Dragon_RightClawAndBiteCombo, BlockSeconds);
	if (!StartAwake(*this, World, Scene))
	{
		return false;
	}
	TestTrue(FString::Printf(TEXT("A player 1100 cm in front with the right claws blocked makes the dragon pick LeftClawSwipe (in %s)"), *Scene.States()), Scene.IsIn(Left));
	TestTrue(TEXT("LeftClawSwipe runs the attack ability"), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_Attack));
	const float Seconds = TickWhileIn(World, Scene, Left, 10.f);
	TestTrue(FString::Printf(TEXT("The finished LeftClawSwipe goes to Recover (in %s after %.2f s)"), *Scene.States(), Seconds), Scene.IsIn(TEXT("Recover")));
	TestTrue(TEXT("The finished LeftClawSwipe is on cooldown"), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::Cooldown_Dragon_LeftClawSwipe));
	Scene.Tree->StopLogic(TEXT("Test end"));
	return true;
}

bool FBFDragonLeftClawSlamTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	// The left slam shares 700-950 cm in front with the right slam. With the right slam on cooldown it is the only pattern there
	// (the roar is on cooldown from the awakening), so the tree must reach it and run it to Recover with its own cooldown.
	const FName Left = TEXT("LeftClawSlam");
	FBFTestWorld World;
	FDragonAIScene Scene;
	if (!SpawnPlayer(*this, World, FVector(800.f, 0.f, 0.f), Scene) || !SpawnDragon(*this, World, Scene))
	{
		return false;
	}
	constexpr float BlockSeconds = 60.f;
	UBFTagCooldownEffect::Apply(*Scene.DragonASC, BFGameplayTags::Cooldown_Dragon_RightClawSlam, BlockSeconds);
	if (!StartAwake(*this, World, Scene))
	{
		return false;
	}
	TestTrue(FString::Printf(TEXT("A player 800 cm in front with the right slam blocked makes the dragon pick LeftClawSlam (in %s)"), *Scene.States()), Scene.IsIn(Left));
	TestTrue(TEXT("LeftClawSlam runs the attack ability"), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_Attack));
	TestFalse(TEXT("The cooldown does not start with the attack"), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::Cooldown_Dragon_LeftClawSlam));
	const float Seconds = TickWhileIn(World, Scene, Left, 10.f);
	TestTrue(FString::Printf(TEXT("The finished LeftClawSlam goes to Recover (in %s after %.2f s)"), *Scene.States(), Seconds), Scene.IsIn(TEXT("Recover")));
	TestTrue(TEXT("The finished LeftClawSlam is on cooldown"), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::Cooldown_Dragon_LeftClawSlam));
	Scene.Tree->StopLogic(TEXT("Test end"));
	return true;
}

bool FBFDragonPatternCooldownTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	// LineBreath and RearingFireballs reach this far. RearingFireballs stays blocked, so LineBreath is the only pattern in range.
	const FName Breath = TEXT("LineBreath");
	FBFTestWorld World;
	FDragonAIScene Scene;
	if (!SpawnPlayer(*this, World, FVector(3000.f, 0.f, 0.f), Scene) || !SpawnDragon(*this, World, Scene))
	{
		return false;
	}
	constexpr float BlockSeconds = 60.f;
	UBFTagCooldownEffect::Apply(*Scene.DragonASC, BFGameplayTags::Cooldown_Dragon_RearingFireballs, BlockSeconds);
	// Counted from before the awakening, so it ends while the dragon approaches.
	constexpr float CooldownSeconds = 13.f;
	UBFTagCooldownEffect::Apply(*Scene.DragonASC, BFGameplayTags::Cooldown_Dragon_LineBreath, CooldownSeconds);
	if (!StartAwake(*this, World, Scene))
	{
		return false;
	}
	TestTrue(TEXT("The pattern is still on cooldown when the dragon is awake"), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::Cooldown_Dragon_LineBreath));
	TestTrue(FString::Printf(TEXT("The dragon approaches while the only pattern in range is on cooldown (in %s)"), *Scene.States()), Scene.IsIn(TEXT("Approach")));
	while (Scene.IsIn(TEXT("Approach")) && Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::Cooldown_Dragon_LineBreath))
	{
		Tick(World);
	}
	TestFalse(FString::Printf(TEXT("The approach goes on until the cooldown ends (in %s)"), *Scene.States()), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::Cooldown_Dragon_LineBreath));
	TickWhileIn(World, Scene, TEXT("Approach"), 0.1f);
	TestTrue(FString::Printf(TEXT("The approach gives way to the pattern once its cooldown tag is gone (in %s)"), *Scene.States()), Scene.IsIn(Breath));
	Scene.Tree->StopLogic(TEXT("Test end"));
	return true;
}

bool FBFDragonDeathFromAnyStateTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	struct FCase
	{
		FName State;
		FVector PlayerLocation;
		// The state the awake dragon picks here. It runs to its end to reach State.
		FName StartState;
		// Put on before the dragon wakes, so the patterns in range cannot run.
		TArray<FGameplayTag> BlockedPatterns;
	};
	const FCase Cases[] = {
		{ TEXT("Dormant"), FVector(5000.f, 0.f, 0.f), NAME_None },
		{ TEXT("Awaken"), FVector(2000.f, 0.f, 0.f), NAME_None },
		// The three claws share 950-1250 cm in front, so the two single swipes are blocked to leave the combo.
		{ TEXT("RightClawAndBiteCombo"), FVector(1100.f, 0.f, 0.f), NAME_None, { BFGameplayTags::Cooldown_Dragon_RightClawSwipe, BFGameplayTags::Cooldown_Dragon_LeftClawSwipe } },
		{ TEXT("Recover"), FVector(1100.f, 0.f, 0.f), TEXT("RightClawAndBiteCombo"), { BFGameplayTags::Cooldown_Dragon_RightClawSwipe, BFGameplayTags::Cooldown_Dragon_LeftClawSwipe } },
		{ TEXT("Turn"), FVector(0.f, 1200.f, 0.f), NAME_None },
		{ TEXT("Approach"), FVector(5000.f, 0.f, 0.f), NAME_None },
		{ TEXT("Wait"), FVector(500.f, 0.f, 0.f), NAME_None, { BFGameplayTags::Cooldown_Dragon_RearingFireballs } }
	};
	for (const FCase& Case : Cases)
	{
		FBFTestWorld World;
		FDragonAIScene Scene;
		if (!SpawnPlayer(*this, World, Case.PlayerLocation, Scene) || !SpawnDragon(*this, World, Scene))
		{
			return false;
		}
		for (const FGameplayTag& BlockedPattern : Case.BlockedPatterns)
		{
			constexpr float BlockSeconds = 60.f;
			UBFTagCooldownEffect::Apply(*Scene.DragonASC, BlockedPattern, BlockSeconds);
		}
		if (Case.State == TEXT("Dormant") || Case.State == TEXT("Awaken"))
		{
			Scene.Tree->StartLogic();
			Tick(World);
			Tick(World);
		}
		else if (!StartAwake(*this, World, Scene))
		{
			return false;
		}
		if (!Case.StartState.IsNone())
		{
			TickWhileIn(World, Scene, Case.StartState, 10.f);
		}
		TestTrue(FString::Printf(TEXT("The dragon is in %s before it dies (in %s)"), *Case.State.ToString(), *Scene.States()), Scene.IsIn(Case.State));
		KillDragon(Scene);
		Tick(World);
		TestTrue(FString::Printf(TEXT("Death in %s goes to Dead (in %s)"), *Case.State.ToString(), *Scene.States()), Scene.IsIn(TEXT("Dead")));
		constexpr float AfterDeathSeconds = 1.f;
		const UAnimMontage* Death = LoadObject<UAnimMontage>(nullptr, DeathMontagePath);
		const float WatchSeconds = Death->GetPlayLength() + AfterDeathSeconds;
		const float DeadSeconds = TickWhileIn(World, Scene, TEXT("Dead"), WatchSeconds);
		TestTrue(FString::Printf(TEXT("The dragon stays in Dead (%.2f s)"), DeadSeconds), DeadSeconds >= WatchSeconds);
		// The boss health bar stays until its delayed fill has drained: a dead dragon is still engaged.
		TestTrue(TEXT("A dead dragon is dead and still engaged"), Scene.Dragon->GetCombat()->IsDead() && Scene.Dragon->GetCombat()->IsEngaged());
		const UAnimInstance* AnimInstance = Scene.Dragon->GetMesh()->GetAnimInstance();
		TestTrue(TEXT("The death montage stays on after its end"), AnimInstance->Montage_IsActive(Death));
		TestEqual(TEXT("The dragon holds the last pose of the death montage"), AnimInstance->Montage_GetPosition(Death), Death->GetPlayLength(), 0.01f);
		TestFalse(TEXT("The dead dragon does not attack"), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_Attack));
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

// Spec Q-029 AC1: the user chose the whole death clip at its own speed, blended in the standard way. An inertialized blend would need a node in
// ABP_Dragon that serves it.
bool FBFDragonDeathMontageTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	const UAnimMontage* Death = LoadObject<UAnimMontage>(nullptr, DeathMontagePath);
	const UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, DeathClipPath);
	const UAnimBlueprintGeneratedClass* AnimClass = LoadObject<UAnimBlueprintGeneratedClass>(nullptr, AnimClassPath);
	if (!TestNotNull(TEXT("AM_Dragon_Death loads"), Death) || !TestNotNull(TEXT("AS_Dragon_Death loads"), Clip) || !TestNotNull(TEXT("ABP_Dragon loads"), AnimClass)
		|| !TestEqual(TEXT("Slots of the montage"), Death->SlotAnimTracks.Num(), 1) || !TestEqual(TEXT("Segments of the slot"), Death->SlotAnimTracks[0].AnimTrack.AnimSegments.Num(), 1))
	{
		return false;
	}
	constexpr float Tolerance = 0.001f;
	const FAnimSegment& Segment = Death->SlotAnimTracks[0].AnimTrack.AnimSegments[0];
	TestTrue(TEXT("The montage plays AS_Dragon_Death"), Segment.GetAnimReference() == Clip);
	TestEqual(TEXT("The segment starts the montage"), Segment.StartPos, 0.f, Tolerance);
	TestEqual(TEXT("The clip plays from its start"), Segment.AnimStartTime, 0.f, Tolerance);
	TestEqual(TEXT("The clip plays to its end"), Segment.AnimEndTime, Clip->GetPlayLength(), Tolerance);
	TestEqual(TEXT("The montage is as long as the clip"), Death->GetPlayLength(), Clip->GetPlayLength(), Tolerance);
	TestEqual(TEXT("The clip plays at its own speed"), Segment.AnimPlayRate * Death->RateScale * Clip->RateScale, 1.f, Tolerance);
	TestTrue(TEXT("The blend in is a standard blend"), Death->BlendModeIn == EMontageBlendMode::Standard);
	TestEqual(TEXT("Blend in time"), Death->BlendIn.GetBlendTime(), 0.25f, Tolerance);
	for (const FStructProperty* Node : AnimClass->GetAnimNodeProperties())
	{
		TestFalse(FString::Printf(TEXT("%s is not a Dead Blending node"), *Node->GetName()), Node->Struct->IsChildOf(FAnimNode_DeadBlending::StaticStruct()));
	}
	return true;
}

// Spec Q-029 AC2: the banner covers the middle of the screen, so it waits until the body is down. The body is down when the pelvis and the
// chest are at the height they lie at, and stay there.
bool FBFDragonDeathFallTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	struct FCase
	{
		FName State;
		FVector PlayerLocation;
		TArray<FGameplayTag> BlockedPatterns;
		// How long the dragon has been in State when it dies.
		float SecondsInState;
	};
	const FCase Cases[] = {
		{ TEXT("Wait"), FVector(500.f, 0.f, 0.f), { BFGameplayTags::Cooldown_Dragon_RearingFireballs }, 0.5f },
		// The rear on the hind legs is the pose farthest from the fall.
		{ TEXT("RearingFireballs"), FVector(2500.f, 0.f, 0.f), { BFGameplayTags::Cooldown_Dragon_LineBreath }, 3.f },
		{ TEXT("RightClawAndBiteCombo"), FVector(1100.f, 0.f, 0.f), { BFGameplayTags::Cooldown_Dragon_RightClawSwipe, BFGameplayTags::Cooldown_Dragon_LeftClawSwipe }, 1.f }
	};
	constexpr double LyingTolerance = 25.;
	constexpr double MaxLyingHeight = 200.;
	const FName BodyBones[] = { TEXT("Pelvis"), TEXT("Spine_03") };
	const UBFResultSettings* Result = LoadObject<UBFResultSettings>(nullptr, ResultSettingsPath);
	if (!TestNotNull(TEXT("DA_ResultScreen loads"), Result))
	{
		return false;
	}
	const float BannerSeconds = Result->VictoryBanner.DelaySeconds;
	for (const FCase& Case : Cases)
	{
		const FString Name = Case.State.ToString();
		FBFTestWorld World;
		FDragonAIScene Scene;
		if (!SpawnPlayer(*this, World, Case.PlayerLocation, Scene) || !SpawnDragon(*this, World, Scene))
		{
			return false;
		}
		for (const FGameplayTag& BlockedPattern : Case.BlockedPatterns)
		{
			constexpr float BlockSeconds = 60.f;
			UBFTagCooldownEffect::Apply(*Scene.DragonASC, BlockedPattern, BlockSeconds);
		}
		if (!StartAwake(*this, World, Scene))
		{
			return false;
		}
		constexpr float ReachStateSeconds = 15.f;
		for (float Seconds = 0.f; !Scene.IsIn(Case.State) && Seconds < ReachStateSeconds; Seconds += TickSeconds)
		{
			Tick(World);
		}
		TickWhileIn(World, Scene, Case.State, Case.SecondsInState);
		TestTrue(FString::Printf(TEXT("The dragon is in %s before it dies (in %s)"), *Name, *Scene.States()), Scene.IsIn(Case.State));

		const USkeletalMeshComponent* Mesh = Scene.Dragon->GetMesh();
		const auto GetBodyHeights = [&Scene, Mesh, &BodyBones]()
		{
			const double Floor = Scene.Dragon->GetActorLocation().Z - Scene.Dragon->GetSimpleCollisionHalfHeight();
			return FVector2D(Mesh->GetBoneLocation(BodyBones[0]).Z - Floor, Mesh->GetBoneLocation(BodyBones[1]).Z - Floor);
		};
		KillDragon(Scene);
		TArray<FVector2D> Heights;
		const UAnimMontage* Death = LoadObject<UAnimMontage>(nullptr, DeathMontagePath);
		constexpr float AfterDeathSeconds = 1.f;
		const float WatchSeconds = Death->GetPlayLength() + AfterDeathSeconds;
		for (float Seconds = 0.f; Seconds < WatchSeconds; Seconds += TickSeconds)
		{
			Tick(World);
			Heights.Add(GetBodyHeights());
		}
		const FVector2D Lying = Heights.Last();
		const int32 LastUp = Heights.FindLastByPredicate([&Lying](const FVector2D& Height) { return Height.X > Lying.X + LyingTolerance || Height.Y > Lying.Y + LyingTolerance; });
		// The index of a sample is the ticks before it, so the first sample down is one tick after the last one up.
		const float FallSeconds = (LastUp + 2) * TickSeconds;
		AddInfo(FString::Printf(TEXT("Killed in %s: down after %.2f s, lying at pelvis %.0f chest %.0f cm, the victory banner starts after %.2f s"), *Name, FallSeconds, Lying.X, Lying.Y, BannerSeconds));
		TestTrue(FString::Printf(TEXT("Killed in %s: the dragon stood and fell"), *Name), LastUp != INDEX_NONE);
		TestTrue(FString::Printf(TEXT("Killed in %s: the body is down (%.2f s) before the victory banner starts (%.2f s)"), *Name, FallSeconds, BannerSeconds), FallSeconds < BannerSeconds);
		TestTrue(FString::Printf(TEXT("Killed in %s: the dragon lies on the floor (pelvis %.0f, chest %.0f)"), *Name, Lying.X, Lying.Y), Lying.X < MaxLyingHeight && Lying.Y < MaxLyingHeight);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

bool FBFDragonNoTargetTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	FBFTestWorld World;
	FDragonAIScene Scene;
	if (!SpawnDragon(*this, World, Scene))
	{
		return false;
	}
	// Longer than every pattern's dwell.
	constexpr float WatchSeconds = 8.f;
	Scene.Tree->StartLogic();
	Tick(World);
	const float DormantSeconds = TickWhileIn(World, Scene, TEXT("Dormant"), WatchSeconds);
	TestTrue(FString::Printf(TEXT("A dragon without a target stays Dormant (left it after %.2f s, in %s)"), DormantSeconds, *Scene.States()), DormantSeconds >= WatchSeconds);
	Scene.Tree->StopLogic(TEXT("Start again awake"));
	if (!StartAwake(*this, World, Scene))
	{
		return false;
	}
	const float Seconds = TickWhileIn(World, Scene, TEXT("Wait"), WatchSeconds);
	TestTrue(FString::Printf(TEXT("An awake dragon without a target only waits (left Wait after %.2f s, in %s)"), Seconds, *Scene.States()), Seconds >= WatchSeconds);
	Scene.Tree->StopLogic(TEXT("Test end"));
	return true;
}

bool FBFDragonDeadPlayerTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	// The player is already dead when the dragon first picks. With a living player each place makes it attack, turn or approach at once.
	struct FCase
	{
		const TCHAR* Name;
		FVector PlayerLocation;
		float WatchSeconds;
	};
	const FCase Cases[] = {
		{ TEXT("Close in front"), FVector(1100.f, 0.f, 0.f), LongWatchSeconds },
		{ TEXT("In projectile range"), FVector(2500.f, 0.f, 0.f), ShortWatchSeconds },
		{ TEXT("Behind"), FVector(-1400.f, 0.f, 0.f), ShortWatchSeconds },
		{ TEXT("At the side"), FVector(0.f, 1200.f, 0.f), ShortWatchSeconds },
		{ TEXT("Far away"), FVector(5000.f, 0.f, 0.f), ShortWatchSeconds }
	};
	for (const FCase& Case : Cases)
	{
		FBFTestWorld World;
		FDragonAIScene Scene;
		if (!SpawnPlayer(*this, World, Case.PlayerLocation, Scene) || !SpawnDragon(*this, World, Scene) || !World.StandOnFloor(*Scene.Dragon))
		{
			return false;
		}
		SetPlayerDead(Scene, true);
		if (!StartAwake(*this, World, Scene))
		{
			return false;
		}
		ExpectRests(*this, World, Scene, Case.Name, Case.WatchSeconds);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

bool FBFDragonPlayerDiesInAttackTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	struct FCase
	{
		const TCHAR* Name;
		FVector PlayerLocation;
		float WatchSeconds;
	};
	const FCase Cases[] = {
		{ TEXT("Melee"), FVector(1100.f, 0.f, 0.f), LongWatchSeconds },
		{ TEXT("Projectile"), FVector(2500.f, 0.f, 0.f), ShortWatchSeconds }
	};
	for (const FCase& Case : Cases)
	{
		FBFTestWorld World;
		FDragonAIScene Scene;
		if (!SpawnPlayer(*this, World, Case.PlayerLocation, Scene) || !SpawnDragon(*this, World, Scene) || !World.StandOnFloor(*Scene.Dragon) || !StartAwake(*this, World, Scene))
		{
			return false;
		}
		const FString Attack = Scene.States();
		if (!TestTrue(FString::Printf(TEXT("%s: the dragon attacks before the player dies (in %s)"), Case.Name, *Attack), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_Attack)))
		{
			return false;
		}
		int32 EndedCount = 0;
		int32 CancelledCount = 0;
		const FDelegateHandle EndedHandle = Scene.DragonASC->OnAbilityEnded.AddLambda([&EndedCount, &CancelledCount](const FAbilityEndedData& Data)
		{
			++EndedCount;
			CancelledCount += Data.bWasCancelled ? 1 : 0;
		});
		constexpr float BeforeDeathSeconds = 0.2f;
		TickWhileIn(World, Scene, TEXT("Attack"), BeforeDeathSeconds);
		SetPlayerDead(Scene, true);
		Tick(World);
		TestEqual(FString::Printf(TEXT("%s: the attack goes on when the player dies"), Case.Name), Scene.States(), Attack);
		const float Seconds = TickWhileIn(World, Scene, TEXT("Attack"), 20.f);
		TestTrue(FString::Printf(TEXT("%s: the attack ends in Recover (in %s after %.2f s)"), Case.Name, *Scene.States(), Seconds), Scene.IsIn(TEXT("Recover")));
		TestEqual(FString::Printf(TEXT("%s: the attack ended once"), Case.Name), EndedCount, 1);
		TestEqual(FString::Printf(TEXT("%s: the attack was not cancelled"), Case.Name), CancelledCount, 0);
		TickWhileIn(World, Scene, TEXT("Recover"), 10.f);
		ExpectRests(*this, World, Scene, Case.Name, Case.WatchSeconds);
		TestEqual(FString::Printf(TEXT("%s: no other attack ran"), Case.Name), EndedCount, 1);
		Scene.DragonASC->OnAbilityEnded.Remove(EndedHandle);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

bool FBFDragonPlayerDiesInMoveTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	struct FCase
	{
		const TCHAR* State;
		FVector PlayerLocation;
		// A walk stops at once. A turn plays to its end: its facing was fixed when it started.
		float MaxSecondsAfterDeath;
	};
	const FCase Cases[] = {
		{ TEXT("Approach"), FVector(5000.f, 0.f, 0.f), 2.f * TickSeconds },
		{ TEXT("Turn"), FVector(0.f, 1200.f, 0.f), 10.f }
	};
	for (const FCase& Case : Cases)
	{
		FBFTestWorld World;
		FDragonAIScene Scene;
		if (!SpawnPlayer(*this, World, Case.PlayerLocation, Scene) || !SpawnDragon(*this, World, Scene) || !World.StandOnFloor(*Scene.Dragon) || !StartAwake(*this, World, Scene))
		{
			return false;
		}
		constexpr float BeforeDeathSeconds = 0.5f;
		TickWhileIn(World, Scene, Case.State, BeforeDeathSeconds);
		TestTrue(FString::Printf(TEXT("The dragon is in %s before the player dies (in %s)"), Case.State, *Scene.States()), Scene.IsIn(Case.State));
		SetPlayerDead(Scene, true);
		TickWhileIn(World, Scene, Case.State, Case.MaxSecondsAfterDeath);
		TestTrue(FString::Printf(TEXT("%s gives way to Wait after the player dies (in %s)"), Case.State, *Scene.States()), Scene.IsIn(TEXT("Wait")));
		ExpectRests(*this, World, Scene, Case.State, ShortWatchSeconds);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

// Spec Q-032 AC2: the turn hands over to the attack in the tick in which it can be left.
bool FBFDragonTurnToAttackTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	struct FCase
	{
		// No attack fits here before the turn. After it a front attack does.
		float Distance;
		float Angle;
		TObjectPtr<UAnimMontage> UBFBossLocomotionSettings::* Montage;
	};
	const FCase Cases[] = {
		{ 1100.f, 90.f, &UBFBossLocomotionSettings::TurnRightMontage },
		{ 1100.f, -90.f, &UBFBossLocomotionSettings::TurnLeftMontage },
		{ 850.f, 45.f, &UBFBossLocomotionSettings::TurnSmallRightMontage },
		{ 850.f, -45.f, &UBFBossLocomotionSettings::TurnSmallLeftMontage }
	};
	for (const FCase& Case : Cases)
	{
		FBFTestWorld World;
		FDragonAIScene Scene;
		const FVector PlayerLocation = FRotator(0.f, Case.Angle, 0.f).RotateVector(FVector(Case.Distance, 0.f, 0.f));
		if (!SpawnPlayer(*this, World, PlayerLocation, Scene) || !SpawnDragon(*this, World, Scene) || !World.StandOnFloor(*Scene.Dragon) || !StartAwake(*this, World, Scene))
		{
			return false;
		}
		const UBFBossLocomotionSettings* Settings = Scene.Dragon->GetLocomotion()->GetSettings();
		const UAnimMontage* Turn = Settings ? (Settings->*Case.Montage).Get() : nullptr;
		if (!TestNotNull(TEXT("The turn montage is set"), Turn))
		{
			return false;
		}
		const FString Name = Turn->GetName();
		const UAnimInstance* AnimInstance = Scene.Dragon->GetMesh()->GetAnimInstance();
		TestTrue(FString::Printf(TEXT("%s: a player %.0f cm away at %.0f degrees starts this turn (in %s)"), *Name, Case.Distance, Case.Angle, *Scene.States()),
			Scene.IsIn(TEXT("Turn")) && AnimInstance->Montage_IsPlaying(Turn));
		float LastPosition = 0.f;
		constexpr float MaxTurnSeconds = 5.f;
		for (float Seconds = 0.f; Scene.IsIn(TEXT("Turn")) && Seconds < MaxTurnSeconds; Seconds += TickSeconds)
		{
			LastPosition = AnimInstance->Montage_GetPosition(Turn);
			Tick(World);
		}
		const float LeavePosition = Turn->GetPlayLength() - Settings->TurnInterruptibleBeforeEnd;
		AddInfo(FString::Printf(TEXT("%s: left at %.3f of %.3f s, can be left from %.3f s, then %s"), *Name, LastPosition, Turn->GetPlayLength(), LeavePosition, *Scene.States()));
		TestTrue(FString::Printf(TEXT("%s: the turn runs until it can be left and not longer (%.3f s, from %.3f s)"), *Name, LastPosition, LeavePosition),
			LastPosition >= LeavePosition - 2.f * TickSeconds && LastPosition <= LeavePosition + 2.f * TickSeconds);
		TestTrue(FString::Printf(TEXT("%s: the state after the turn is an attack (in %s)"), *Name, *Scene.States()),
			Scene.IsIn(TEXT("Attack")) && Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_Attack));
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

// Spec Q-032 AC3: both places have no attack that fits, and the awakening has put Roar on its 30 s cooldown.
bool FBFDragonNoAttackRoarTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	struct FCase
	{
		const TCHAR* Name;
		float Distance;
		float Angle;
	};
	const FCase Cases[] = {
		{ TEXT("At the side, closer than the turning claws"), 500.f, 90.f },
		{ TEXT("Close in front"), 600.f, 0.f }
	};
	constexpr float RoarCooldownSeconds = 30.f;
	for (const FCase& Case : Cases)
	{
		FBFTestWorld World;
		FDragonAIScene Scene;
		const FVector PlayerLocation = FRotator(0.f, Case.Angle, 0.f).RotateVector(FVector(Case.Distance, 0.f, 0.f));
		if (!SpawnPlayer(*this, World, PlayerLocation, Scene) || !SpawnDragon(*this, World, Scene) || !World.StandOnFloor(*Scene.Dragon) || !StartAwake(*this, World, Scene))
		{
			return false;
		}
		const float Seconds = TickStuckUntilAttack(World, Scene, Case.Distance, Case.Angle, LongWatchSeconds);
		ExpectIdleRoar(*this, Scene, Case.Name, Seconds);
		TestTrue(FString::Printf(TEXT("%s: Roar was still on cooldown"), Case.Name), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::Cooldown_Dragon_Roar));
		TickWhileIn(World, Scene, IdleRoar, 10.f);
		const float Remaining = CooldownRemaining(Scene, BFGameplayTags::Cooldown_Dragon_Roar);
		TestTrue(FString::Printf(TEXT("%s: the roar puts Roar on its whole cooldown again (%.2f s left)"), Case.Name, Remaining),
			Remaining > RoarCooldownSeconds - 0.5f && Remaining <= RoarCooldownSeconds);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

bool FBFDragonNoAttackRestartTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	constexpr float BlockSeconds = 60.f;
	{
		// An attack in front, then the player goes close to the side, where no attack fits.
		FBFTestWorld World;
		FDragonAIScene Scene;
		if (!SpawnPlayer(*this, World, FVector(850.f, 0.f, 0.f), Scene) || !SpawnDragon(*this, World, Scene) || !World.StandOnFloor(*Scene.Dragon) || !StartAwake(*this, World, Scene))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("The dragon attacks the player in front (in %s)"), *Scene.States()), Scene.IsIn(TEXT("Attack")));
		const float AttackSeconds = TickWhileIn(World, Scene, TEXT("Attack"), 20.f);
		// Without this the time since the awakening alone could hold the roar back.
		TestTrue(FString::Printf(TEXT("The attack is part of the time since the awakening (%.2f s)"), AttackSeconds), AttackSeconds > NoAttackMaxSeconds - NoAttackSeconds);
		ExpectIdleRoar(*this, Scene, TEXT("After an attack"), TickStuckUntilAttack(World, Scene, 500.f, 90.f, LongWatchSeconds));
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	{
		// The player leaves the roar's 1500 cm for a moment. The long range attacks that reach there are blocked.
		FBFTestWorld World;
		FDragonAIScene Scene;
		if (!SpawnPlayer(*this, World, FVector(600.f, 0.f, 0.f), Scene) || !SpawnDragon(*this, World, Scene) || !World.StandOnFloor(*Scene.Dragon))
		{
			return false;
		}
		UBFTagCooldownEffect::Apply(*Scene.DragonASC, BFGameplayTags::Cooldown_Dragon_RearingFireballs, BlockSeconds);
		UBFTagCooldownEffect::Apply(*Scene.DragonASC, BFGameplayTags::Cooldown_Dragon_LineBreath, BlockSeconds);
		if (!StartAwake(*this, World, Scene))
		{
			return false;
		}
		constexpr float CloseSeconds = 5.f;
		constexpr float AwaySeconds = 0.5f;
		TickStuckUntilAttack(World, Scene, 600.f, 0.f, CloseSeconds);
		TickStuckUntilAttack(World, Scene, 1600.f, 0.f, AwaySeconds);
		TestFalse(FString::Printf(TEXT("No attack starts before the player is back (in %s)"), *Scene.States()), Scene.IsIn(TEXT("Attack")));
		ExpectIdleRoar(*this, Scene, TEXT("After leaving 15 m"), TickStuckUntilAttack(World, Scene, 600.f, 0.f, LongWatchSeconds));
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

bool FBFDragonRetryAfterRestTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonAITestData;

	FBFTestWorld World;
	FDragonAIScene Scene;
	if (!SpawnPlayer(*this, World, FVector(1100.f, 0.f, 0.f), Scene) || !SpawnDragon(*this, World, Scene) || !World.StandOnFloor(*Scene.Dragon))
	{
		return false;
	}
	SetPlayerDead(Scene, true);
	if (!StartAwake(*this, World, Scene))
	{
		return false;
	}
	ExpectRests(*this, World, Scene, TEXT("Before the retry"), ShortWatchSeconds);
	SetPlayerDead(Scene, false);
	Scene.Dragon->ResetForRetry();
	TestTrue(FString::Printf(TEXT("The retry puts the dragon back to Dormant (in %s)"), *Scene.States()), Scene.IsIn(TEXT("Dormant")));
	Tick(World);
	Tick(World);
	TestTrue(FString::Printf(TEXT("The living player wakes the dragon again (in %s)"), *Scene.States()), Scene.IsIn(TEXT("Awaken")));
	const FVector PlayerLocation(1100.f, 0.f, 0.f);
	for (float Seconds = 0.f; Scene.IsIn(TEXT("Awaken")) && Seconds < 20.f; Seconds += TickSeconds)
	{
		Scene.Player->SetActorLocation(PlayerLocation);
		Tick(World);
	}
	TestTrue(FString::Printf(TEXT("The awake dragon attacks the living player (in %s)"), *Scene.States()),
		Scene.IsIn(TEXT("Attack")) && Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_Attack));
	Scene.Tree->StopLogic(TEXT("Test end"));
	return true;
}

#endif
