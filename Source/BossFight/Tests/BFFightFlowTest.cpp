#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AIController.h"
#include "AITypes.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "AbilitySystem/BFTagCooldownEffect.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossCombatSettings.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "Boss/BFBossProjectileComponent.h"
#include "Boss/BFBossProjectileDefinition.h"
#include "Boss/BFBossWoundComponent.h"
#include "Boss/BFBossWoundSettings.h"
#include "Camera/BFCameraRequestComponent.h"
#include "Camera/CameraShakeBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Combat/BFHitSweepComponent.h"
#include "Combat/BFWeaponDefinition.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StateTreeAIComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "GameplayEffect.h"
#include "Player/BFFightFlowSubsystem.h"
#include "Player/BFGameMode.h"
#include "Tests/BFTestBossAwakening.h"
#include "Tests/BFTestPrimitiveData.h"
#include "Tests/BFTestWorld.h"
#include "UObject/StrongObjectPtr.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFRetryAfterPlayerDeathTest, "BossFight.Flow.RetryAfterPlayerDeath",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFRetryRespawnsAtPlayerStartTest, "BossFight.Flow.RetryRespawnsAtPlayerStart",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFRetryResetsDragonTest, "BossFight.Flow.RetryResetsDragon",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFRetryAwakensAgainTest, "BossFight.Flow.RetryAwakensAgain",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFFightFlowTestData
{
	const TCHAR* const PlayerClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const ShakeClassPath = TEXT("/Game/_BossFight/Dragon/Cues/CS_Dragon_DiveSlam.CS_Dragon_DiveSlam_C");
	const TCHAR* const CombatSettingsPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Combat.DA_Dragon_Combat");
	const TCHAR* const FireballPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Projectile_Fireball.DA_Dragon_Projectile_Fireball");
	// A definition with an emit interval, so an emitter left running sends more spheres.
	const TCHAR* const BreathPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Projectile_Breath.DA_Dragon_Projectile_Breath");
	const TCHAR* const DormantMontageName = TEXT("AM_Dragon_Stand");
	const TCHAR* const AwakenMontageName = TEXT("AM_Dragon_Equip");
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float DummyHP = 100000.f;
	// Longer than the death sequence and the whole test, so no cooldown runs out before the retry.
	constexpr float CooldownSeconds = 60.f;
	constexpr float AwakenMaxSeconds = 20.f;
	// Longer than the 5.5 s after which the player used to stand up on its own.
	constexpr float DeathWatchSeconds = 7.f;
	constexpr float LocationTolerance = 1.f;
	constexpr float YawTolerance = 0.5f;
	constexpr float DormantWatchSeconds = 2.f;
	constexpr float CloseDeathWatchSeconds = 3.f;
	// Away from the origin and turned, so a reset to the origin or to yaw 0 fails.
	const FTransform DragonStart(FRotator(0.f, 30.f, 0.f), FVector(200.f, 100.f, 0.f));

	// A point Forward in front of and Right to the right of the dragon's start.
	FVector FromDragon(float Forward, float Right)
	{
		return DragonStart.TransformPosition(FVector(Forward, Right, 0.f));
	}

	FString Join(const TArray<FName>& Names)
	{
		return FString::JoinBy(Names, TEXT("/"), [](FName Name) { return Name.ToString(); });
	}

	struct FFlowScene
	{
		explicit FFlowScene(TSubclassOf<AGameModeBase> GameModeClass = nullptr) : World(GameModeClass) {}

		FBFTestWorld World;
		ABFBossCharacter* Dragon = nullptr;
		UStateTreeAIComponent* Tree = nullptr;
		UAbilitySystemComponent* DragonASC = nullptr;
		APawn* Player = nullptr;
		UBFFightFlowSubsystem* Flow = nullptr;
		int32 StateTagMismatches = 0;

		bool IsIn(FName State) const { return Tree->GetActiveStateNames().Contains(State); }
		FString States() const { return Join(Tree->GetActiveStateNames()); }
		UAbilitySystemComponent* PlayerASC() const { return CastChecked<ABFCharacterBase>(Player)->GetAbilitySystemComponent(); }

		void Tick()
		{
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, TickSeconds);
			StateTagMismatches += !Dragon || BFTestBossAwakening::DoStateTagsMatchTheTree(*Dragon) ? 0 : 1;
		}

		void TickFor(float Seconds)
		{
			for (float Elapsed = 0.f; Elapsed < Seconds; Elapsed += TickSeconds)
			{
				Tick();
			}
		}

		float TickWhileIn(FName State, float MaxSeconds)
		{
			float Seconds = 0.f;
			while (IsIn(State) && Seconds < MaxSeconds)
			{
				Tick();
				Seconds += TickSeconds;
			}
			return Seconds;
		}
	};

	// A local controller lets the player run its LocalOnly abilities, the death among them. Without a net driver the engine
	// counts only a controller with a ULocalPlayer as local (APlayerController::IsLocalController), and a test world has none.
	bool Possess(FAutomationTestBase& Test, FFlowScene& Scene, bool bLocal)
	{
		APlayerController* Controller = Scene.World.Spawn<APlayerController>();
		if (!Test.TestNotNull(TEXT("Player controller spawns"), Controller) || !Test.TestNotNull(TEXT("Player spawns"), Scene.Player))
		{
			return false;
		}
		if (bLocal)
		{
			Controller->SetAsLocalPlayerController();
		}
		Controller->Possess(Scene.Player);
		CastChecked<ACharacter>(Scene.Player)->GetCharacterMovement()->GravityScale = 0.f;
		return true;
	}

	// The game's player character, which has the death ability and its montage.
	bool SpawnPlayerCharacter(FAutomationTestBase& Test, FFlowScene& Scene, const FTransform& Transform)
	{
		UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, PlayerClassPath);
		if (!Test.TestNotNull(TEXT("Player blueprint loads"), PlayerClass))
		{
			return false;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Scene.Player = Scene.World.Get()->SpawnActor<ABFPlayerCharacter>(PlayerClass, Transform, Params);
		if (!Possess(Test, Scene, true))
		{
			return false;
		}
		// The death montage's rest notify needs the pose to tick in a world without a viewport.
		CastChecked<ACharacter>(Scene.Player)->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		return true;
	}

	// A player pawn that stands where it is put and does not die.
	bool SpawnDummy(FAutomationTestBase& Test, FFlowScene& Scene, const FVector& Location)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Scene.Player = Scene.World.Get()->SpawnActor<ABFTrainingDummy>(ABFTrainingDummy::StaticClass(), FTransform(Location), Params);
		if (!Possess(Test, Scene, false))
		{
			return false;
		}
		Scene.PlayerASC()->SetNumericAttributeBase(UBFCombatAttributeSet::GetMaxHPAttribute(), DummyHP);
		Scene.PlayerASC()->SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), DummyHP);
		return true;
	}

	// The dragon stands at DragonStart with its tree stopped.
	bool SpawnDragon(FAutomationTestBase& Test, FFlowScene& Scene)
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
		Scene.Dragon = Scene.World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, DragonStart, Params);
		Scene.Tree = Scene.Dragon ? Scene.Dragon->GetStateTreeAI() : nullptr;
		Scene.Flow = Scene.World.Get()->GetSubsystem<UBFFightFlowSubsystem>();
		if (!Test.TestNotNull(TEXT("Dragon spawns with a boss AI controller"), Scene.Tree) || !Test.TestNotNull(TEXT("The world has a fight flow"), Scene.Flow))
		{
			return false;
		}
		Scene.Dragon->GetCharacterMovement()->GravityScale = 0.f;
		Scene.DragonASC = Scene.Dragon->GetAbilitySystemComponent();
		return true;
	}

	void SetHP(UAbilitySystemComponent& ASC, float HP)
	{
		UGameplayEffect* Effect = NewObject<UGameplayEffect>();
		Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
		FGameplayModifierInfo& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = UBFCombatAttributeSet::GetHPAttribute();
		Modifier.ModifierOp = EGameplayModOp::Override;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(HP));
		ASC.ApplyGameplayEffectToSelf(Effect, 1.f, ASC.MakeEffectContext());
	}

	float HP(const UAbilitySystemComponent& ASC) { return ASC.GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()); }
	float MaxHP(const UAbilitySystemComponent& ASC) { return ASC.GetNumericAttribute(UBFCombatAttributeSet::GetMaxHPAttribute()); }

	float ShownWounds(const FFlowScene& Scene)
	{
		return BFTestPrimitiveData::Read(*Scene.Dragon->GetMesh(), Scene.Dragon->FindComponentByClass<UBFBossWoundComponent>()->Settings->WoundParameter);
	}

	float ShownEyesOut(const FFlowScene& Scene)
	{
		return BFTestPrimitiveData::Read(*Scene.Dragon->GetMesh(), Scene.Dragon->FindComponentByClass<UBFBossWoundComponent>()->Settings->EyesOutParameter);
	}

	float ShownBlood(const FFlowScene& Scene)
	{
		const ABFPlayerCharacter& Player = *CastChecked<ABFPlayerCharacter>(Scene.Player);
		return BFTestPrimitiveData::Read(*Player.GetWeaponMesh(), Player.WeaponDefinition->Blood.AmountParameter);
	}

	void DamageDragon(const FFlowScene& Scene)
	{
		SetHP(*Scene.DragonASC, HP(*Scene.DragonASC) * 0.5f);
	}

	// Starts the tree, wakes the dragon with damage wherever the player is, and leaves it in Phase1. The rising body pushes a close
	// player away, so the player is put back every frame. Only the end of the awakening plays unless the test asks for the whole.
	bool StartAwake(FAutomationTestBase& Test, FFlowScene& Scene, bool bWholeAwakening = false)
	{
		const FVector PlayerLocation = Scene.Player ? Scene.Player->GetActorLocation() : FVector::ZeroVector;
		Scene.Tree->StartLogic();
		Scene.Tick();
		DamageDragon(Scene);
		Scene.Tick();
		if (!bWholeAwakening && !Test.TestTrue(FString::Printf(TEXT("The dragon wakes (in %s)"), *Scene.States()), BFTestBossAwakening::SkipToTheEnd(*Scene.Dragon)))
		{
			return false;
		}
		for (float Seconds = 0.f; Scene.IsIn(TEXT("Awaken")) && Seconds < AwakenMaxSeconds; Seconds += TickSeconds)
		{
			Scene.Player->SetActorLocation(PlayerLocation);
			Scene.Tick();
		}
		return Test.TestTrue(FString::Printf(TEXT("The dragon is awake in Phase1 (in %s)"), *Scene.States()), Scene.IsIn(TEXT("Phase1")));
	}

	TArray<FString> ActiveMontageNames(const ABFBossCharacter& Dragon)
	{
		TArray<FString> Names;
		const UAnimInstance* AnimInstance = Dragon.GetMesh()->GetAnimInstance();
		for (const FAnimMontageInstance* Instance : AnimInstance ? AnimInstance->MontageInstances : TArray<FAnimMontageInstance*>())
		{
			if (Instance && Instance->IsActive())
			{
				Names.Add(GetNameSafe(Instance->Montage));
			}
		}
		return Names;
	}

	int32 CountActiveAbilities(const UAbilitySystemComponent& ASC)
	{
		int32 Count = 0;
		for (const FGameplayAbilitySpec& Spec : ASC.GetActivatableAbilities())
		{
			Count += Spec.IsActive() ? 1 : 0;
		}
		return Count;
	}

	bool IsAtStart(const ABFBossCharacter& Dragon)
	{
		return FVector::Dist(Dragon.GetActorLocation(), DragonStart.GetLocation()) <= LocationTolerance
			&& FMath::Abs(FMath::FindDeltaAngleDegrees(Dragon.GetActorRotation().Yaw, DragonStart.Rotator().Yaw)) <= YawTolerance;
	}

	// AC3 of Q-004: everything the reset puts back, read without a tick after the retry.
	void ExpectDragonReset(FAutomationTestBase& Test, const FFlowScene& Scene, const FString& Case)
	{
		const ABFBossCharacter& Dragon = *Scene.Dragon;
		const UAbilitySystemComponent& ASC = *Scene.DragonASC;
		const auto What = [&Case](const TCHAR* Text) { return FString::Printf(TEXT("%s: %s"), *Case, Text); };

		Test.TestTrue(What(*FString::Printf(TEXT("The dragon is back at its start (at %s yaw %.2f)"), *Dragon.GetActorLocation().ToCompactString(), Dragon.GetActorRotation().Yaw)),
			IsAtStart(Dragon));
		Test.TestEqual(What(TEXT("HP is full")), HP(ASC), MaxHP(ASC));
		Test.TestEqual(What(TEXT("The wounds are gone")), ShownWounds(Scene), 0.f);
		Test.TestEqual(What(TEXT("The eyes have their light")), ShownEyesOut(Scene), 0.f);
		Test.TestFalse(What(TEXT("State.Dead is off")), ASC.HasMatchingGameplayTag(BFGameplayTags::State_Dead));
		Test.TestFalse(What(TEXT("No Cooldown tag is left")), ASC.HasMatchingGameplayTag(BFGameplayTags::Cooldown));
		Test.TestEqual(What(TEXT("No ability is active")), CountActiveAbilities(ASC), 0);
		const TArray<FString> Montages = ActiveMontageNames(Dragon);
		Test.TestTrue(What(*FString::Printf(TEXT("Only the Dormant montage plays (%s)"), *FString::Join(Montages, TEXT(", ")))),
			Montages.Num() == 1 && Montages[0] == DormantMontageName);
		Test.TestTrue(What(TEXT("The dragon does not move")), Dragon.GetVelocity().IsNearlyZero());
		Test.TestEqual(What(TEXT("The dragon does not turn")), static_cast<float>(Dragon.GetCharacterMovement()->RotationRate.Yaw), 0.f);
		Test.TestFalse(What(TEXT("No turn runs")), Dragon.GetLocomotion()->IsTurning());
		Test.TestFalse(What(TEXT("The facing is not locked")), Dragon.GetLocomotion()->IsFacingLocked());
		const AAIController* Controller = Cast<AAIController>(Dragon.GetController());
		Test.TestTrue(What(TEXT("The AI has no focus")), Controller && !Controller->GetFocusActor() && !FAISystem::IsValidLocation(Controller->GetFocalPoint()));
		Test.TestTrue(What(*FString::Printf(TEXT("The tree is Dormant (in %s)"), *Scene.States())), Scene.IsIn(TEXT("Dormant")));
		Test.TestFalse(What(TEXT("The dragon is not engaged")), Dragon.GetCombat()->IsEngaged());
		Test.TestTrue(What(TEXT("State.Dormant is on once and State.Awaken is off")), BFTestBossAwakening::DoStateTagsMatchTheTree(Dragon));
		const UBFBossProjectileComponent* Projectiles = Dragon.FindComponentByClass<UBFBossProjectileComponent>();
		Test.TestEqual(What(TEXT("No projectile is left")), Projectiles ? Projectiles->GetLiveProjectileCount() : 0, 0);
		const UBFHitSweepComponent* HitSweep = Dragon.FindComponentByClass<UBFHitSweepComponent>();
		Test.TestFalse(What(TEXT("No hit window is open")), HitSweep && HitSweep->IsHitWindowActive());
	}

	// A reset that a tick would undo (a focus, a turn rate, a warp target, root motion) shows here.
	void ExpectDormantAtStart(FAutomationTestBase& Test, FFlowScene& Scene, const FString& Case, float Seconds)
	{
		Scene.Tick();
		const FAnimMontageInstance* Sleep = Scene.Dragon->GetMesh()->GetAnimInstance()->GetActiveMontageInstance();
		Test.TestEqual(FString::Printf(TEXT("%s: in the frame after the retry the sleep is the whole pose, with nothing of the standing one"), *Case), Sleep ? Sleep->GetWeight() : 0.f, 1.f);
		const float DormantSeconds = Scene.TickWhileIn(TEXT("Dormant"), Seconds);
		Test.TestTrue(FString::Printf(TEXT("%s: the dragon stays Dormant for %.1f s (%.2f s, in %s)"), *Case, Seconds, DormantSeconds, *Scene.States()), DormantSeconds >= Seconds);
		Test.TestTrue(FString::Printf(TEXT("%s: the dragon stays at its start (at %s yaw %.2f)"), *Case, *Scene.Dragon->GetActorLocation().ToCompactString(), Scene.Dragon->GetActorRotation().Yaw),
			IsAtStart(*Scene.Dragon));
		const UBFBossProjectileComponent* Projectiles = Scene.Dragon->FindComponentByClass<UBFBossProjectileComponent>();
		Test.TestEqual(FString::Printf(TEXT("%s: no projectile is sent while Dormant"), *Case), Projectiles ? Projectiles->GetLiveProjectileCount() : 0, 0);
	}

	// Kills the player, ticks through the death sequence, which starts no retry (spec Q-025 AC1), and then starts the retry as the result
	// menu's Restart does. WhileDead runs before every tick and once more before the retry. False if the retry does not start.
	bool KillPlayerAndRetry(FAutomationTestBase& Test, FFlowScene& Scene, TFunctionRef<void()> WhileDead)
	{
		const int32 CountBefore = Scene.Flow->GetRetryCount();
		SetHP(*Scene.PlayerASC(), 0.f);
		if (!Test.TestTrue(TEXT("The player is dead"), Scene.PlayerASC()->HasMatchingGameplayTag(BFGameplayTags::State_Dead)))
		{
			return false;
		}
		for (float Seconds = 0.f; Seconds < DeathWatchSeconds; Seconds += TickSeconds)
		{
			WhileDead();
			Scene.Tick();
		}
		Test.TestEqual(TEXT("No retry starts on its own after the death sequence"), Scene.Flow->GetRetryCount(), CountBefore);
		Test.TestTrue(TEXT("The player stays dead until the retry"), Scene.PlayerASC()->HasMatchingGameplayTag(BFGameplayTags::State_Dead));
		WhileDead();
		Scene.Flow->StartRetry();
		return Test.TestEqual(TEXT("The retry starts when it is asked for"), Scene.Flow->GetRetryCount(), CountBefore + 1);
	}
}

bool FBFRetryAfterPlayerDeathTest::RunTest(const FString& Parameters)
{
	using namespace BFFightFlowTestData;

	FFlowScene Scene;
	const float AwakenDistance = LoadObject<UBFBossCombatSettings>(nullptr, CombatSettingsPath)->AwakenDistance;
	// Without a game mode the player stands up where it spawned, out of the dragon's reach.
	const FTransform PlayerStart(FRotator(0.f, -150.f, 0.f), FromDragon(AwakenDistance + 2000.f, 0.f));
	if (!SpawnPlayerCharacter(*this, Scene, PlayerStart) || !SpawnDragon(*this, Scene))
	{
		return false;
	}
	TestEqual(TEXT("No retry before the first death"), Scene.Flow->GetRetryCount(), 0);
	if (!StartAwake(*this, Scene))
	{
		return false;
	}
	UBFTagCooldownEffect::Apply(*Scene.DragonASC, BFGameplayTags::Cooldown_Dragon_LineBreath, CooldownSeconds);

	int32 CallbackCount = 0;
	uint64 CallbackFrame = 0;
	Scene.Flow->OnRetryStarted.AddLambda([this, &Scene, &CallbackCount, &CallbackFrame, &PlayerStart](int32 RetryCount)
	{
		++CallbackCount;
		CallbackFrame = GFrameCounter;
		const FString Case = FString::Printf(TEXT("Retry %d"), RetryCount);
		TestFalse(Case + TEXT(": the player is alive"), Scene.PlayerASC()->HasMatchingGameplayTag(BFGameplayTags::State_Dead));
		TestEqual(Case + TEXT(": the player's HP is full"), HP(*Scene.PlayerASC()), MaxHP(*Scene.PlayerASC()));
		TestTrue(Case + FString::Printf(TEXT(": the player stands where it stands up (at %s)"), *Scene.Player->GetActorLocation().ToCompactString()),
			FVector::Dist(Scene.Player->GetActorLocation(), PlayerStart.GetLocation()) <= LocationTolerance);
		TestEqual(Case + TEXT(": the blade is clean"), ShownBlood(Scene), 0.f);
		ExpectDragonReset(*this, Scene, Case);
	});

	// Overwritten every frame while the player is dead: after the retry it holds the moment before the retry.
	struct FBeforeRetry
	{
		bool bDragonHurt = false;
		bool bDragonCooling = false;
		bool bDragonDormant = true;
		bool bPlayerDead = false;
		bool bDragonWounded = false;
		bool bBladeBloody = false;
		FString States;
	} Before;
	const auto ReadBefore = [&Scene, &Before]()
	{
		CastChecked<ABFPlayerCharacter>(Scene.Player)->HandleSlashLanded();
		Before.bBladeBloody = ShownBlood(Scene) > 0.f;
		Before.bDragonWounded = ShownWounds(Scene) > 0.f;
		Before.bDragonHurt = HP(*Scene.DragonASC) < MaxHP(*Scene.DragonASC);
		Before.bDragonCooling = Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::Cooldown);
		Before.bDragonDormant = Scene.IsIn(TEXT("Dormant"));
		Before.bPlayerDead = Scene.PlayerASC()->HasMatchingGameplayTag(BFGameplayTags::State_Dead);
		Before.States = Scene.States();
	};
	const auto ExpectDirty = [this, &Before](const TCHAR* Case)
	{
		TestTrue(FString::Printf(TEXT("%s: in the frame before the retry the dragon is hurt"), Case), Before.bDragonHurt);
		TestTrue(FString::Printf(TEXT("%s: in the frame before the retry the dragon shows wounds"), Case), Before.bDragonWounded);
		TestTrue(FString::Printf(TEXT("%s: in the frame before the retry the blade is bloody"), Case), Before.bBladeBloody);
		TestTrue(FString::Printf(TEXT("%s: in the frame before the retry the dragon has a cooldown"), Case), Before.bDragonCooling);
		TestFalse(FString::Printf(TEXT("%s: in the frame before the retry the dragon is not Dormant (in %s)"), Case, *Before.States), Before.bDragonDormant);
		TestTrue(FString::Printf(TEXT("%s: in the frame before the retry the player is dead"), Case), Before.bPlayerDead);
	};
	if (!KillPlayerAndRetry(*this, Scene, ReadBefore))
	{
		return false;
	}
	ExpectDirty(TEXT("Retry 1"));
	AddInfo(FString::Printf(TEXT("Retry 1 started at frame %llu"), CallbackFrame));
	TestEqual(TEXT("The retry is announced once"), CallbackCount, 1);
	TestEqual(TEXT("The first retry counts 1"), Scene.Flow->GetRetryCount(), 1);

	// A death close to the dragon: it is awake when the player dies, and the player stands up out of its reach.
	constexpr float CloseDistance = 1000.f;
	Scene.Player->SetActorLocation(FromDragon(CloseDistance, 0.f));
	UBFTagCooldownEffect::Apply(*Scene.DragonASC, BFGameplayTags::Cooldown_Dragon_LineBreath, CooldownSeconds);
	Scene.Tick();
	Scene.Tick();
	TestTrue(FString::Printf(TEXT("A player 1000 cm away wakes the dragon (in %s)"), *Scene.States()), Scene.IsIn(TEXT("Awaken")));
	DamageDragon(Scene);
	if (!KillPlayerAndRetry(*this, Scene, ReadBefore))
	{
		return false;
	}
	ExpectDirty(TEXT("Retry 2"));
	AddInfo(FString::Printf(TEXT("Retry 2 started at frame %llu"), CallbackFrame));
	TestEqual(TEXT("Each retry is announced once"), CallbackCount, 2);
	TestEqual(TEXT("The second retry counts 2"), Scene.Flow->GetRetryCount(), 2);
	ExpectDormantAtStart(*this, Scene, TEXT("After a close death"), CloseDeathWatchSeconds);
	Scene.Tree->StopLogic(TEXT("Test end"));
	return true;
}

bool FBFRetryRespawnsAtPlayerStartTest::RunTest(const FString& Parameters)
{
	using namespace BFFightFlowTestData;

	FFlowScene Scene(ABFGameMode::StaticClass());
	const float AwakenDistance = LoadObject<UBFBossCombatSettings>(nullptr, CombatSettingsPath)->AwakenDistance;
	// The PlayerStart, the spawn point and the origin all differ in place and facing.
	const FTransform StartSpot(FRotator(0.f, 45.f, 0.f), FromDragon(-(AwakenDistance + 1500.f), 300.f));
	const FTransform SpawnSpot(FRotator(0.f, -20.f, 0.f), FromDragon(AwakenDistance + 1000.f, -800.f));
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const APlayerStart* PlayerStart = Scene.World.Get()->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), StartSpot, Params);
	if (!TestNotNull(TEXT("PlayerStart spawns"), PlayerStart) || !SpawnPlayerCharacter(*this, Scene, SpawnSpot) || !SpawnDragon(*this, Scene))
	{
		return false;
	}
	AGameModeBase* GameMode = Scene.World.Get()->GetAuthGameMode();
	if (!TestTrue(TEXT("The world runs ABFGameMode"), GameMode && GameMode->IsA<ABFGameMode>()))
	{
		return false;
	}
	TestEqual(TEXT("The game mode finds the PlayerStart"), static_cast<const AActor*>(GameMode->FindPlayerStart(Scene.Player->GetController())), static_cast<const AActor*>(PlayerStart));
	Scene.Tree->StartLogic();
	Scene.Tick();

	UAbilitySystemComponent& PlayerASC = *Scene.PlayerASC();
	const auto SpendVitals = [&PlayerASC]()
	{
		PlayerASC.SetNumericAttributeBase(UBFPlayerAttributeSet::GetStaminaAttribute(), 10.f);
		PlayerASC.SetNumericAttributeBase(UBFPlayerAttributeSet::GetFlaskChargesAttribute(), 1.f);
	};
	if (!KillPlayerAndRetry(*this, Scene, SpendVitals))
	{
		return false;
	}
	const FVector Location = Scene.Player->GetActorLocation();
	AddInfo(FString::Printf(TEXT("Stood up at %s yaw %.2f"), *Location.ToCompactString(), Scene.Player->GetActorRotation().Yaw));
	TestTrue(TEXT("The player stands on the PlayerStart"), FVector::Dist(Location, StartSpot.GetLocation()) <= LocationTolerance);
	TestEqual(TEXT("The player faces as the PlayerStart"), static_cast<float>(FMath::FindDeltaAngleDegrees(Scene.Player->GetActorRotation().Yaw, StartSpot.Rotator().Yaw)), 0.f, YawTolerance);
	TestFalse(TEXT("The player is alive"), PlayerASC.HasMatchingGameplayTag(BFGameplayTags::State_Dead));
	TestEqual(TEXT("HP is full"), HP(PlayerASC), MaxHP(PlayerASC));
	TestEqual(TEXT("Stamina is full"), PlayerASC.GetNumericAttribute(UBFPlayerAttributeSet::GetStaminaAttribute()),
		PlayerASC.GetNumericAttribute(UBFPlayerAttributeSet::GetMaxStaminaAttribute()));
	TestEqual(TEXT("The Flask is full"), PlayerASC.GetNumericAttribute(UBFPlayerAttributeSet::GetFlaskChargesAttribute()),
		PlayerASC.GetNumericAttribute(UBFPlayerAttributeSet::GetMaxFlaskChargesAttribute()));
	TestTrue(FString::Printf(TEXT("The dragon stays Dormant (in %s)"), *Scene.States()), Scene.IsIn(TEXT("Dormant")));
	Scene.Tree->StopLogic(TEXT("Test end"));

	// The camera follows the player with a lag, so a respawn without a cut flies it across the arena. Twice, as the second retry respawns at the same spot.
	const UBFCameraRequestComponent& Camera = *CastChecked<ABFPlayerCharacter>(Scene.Player)->GetCameraRequest();
	APlayerCameraManager* CameraManager = CastChecked<APlayerController>(Scene.Player->GetController())->PlayerCameraManager;
	UClass* ShakeClass = LoadClass<UCameraShakeBase>(nullptr, ShakeClassPath);
	if (!TestNotNull(TEXT("The player has a camera manager"), CameraManager) || !TestNotNull(TEXT("The dive's shake loads"), ShakeClass))
	{
		return false;
	}
	// Uses up the cut of the retry above.
	Scene.Tick();
	for (int32 Retry = 1; Retry <= 2; ++Retry)
	{
		Scene.Player->SetActorLocation(SpawnSpot.GetLocation());
		const TStrongObjectPtr<UCameraShakeBase> Shake(CameraManager->StartCameraShake(ShakeClass));
		Scene.Tick();
		TestFalse(FString::Printf(TEXT("The camera follows before retry %d"), Retry), Camera.WasLastUpdateCut());
		TestTrue(FString::Printf(TEXT("The camera shakes before retry %d"), Retry), Shake && Shake->IsActive());
		Scene.Flow->StartRetry();
		TestFalse(FString::Printf(TEXT("The camera shakes after retry %d"), Retry), Shake && Shake->IsActive());
		Scene.Tick();
		TestTrue(FString::Printf(TEXT("The camera cuts in the first tick after retry %d"), Retry), Camera.WasLastUpdateCut());
	}
	return true;
}

bool FBFRetryResetsDragonTest::RunTest(const FString& Parameters)
{
	using namespace BFFightFlowTestData;

	enum class EReach : uint8 { Attack, Awake, PatternEnd, Dead, Fireball, HitWindow };
	struct FCase
	{
		const TCHAR* Name;
		FName State;
		FVector2D PlayerFromDragon;
		EReach Reach;
		// Put on before the dragon wakes, so only the pattern the case needs can run.
		TArray<FGameplayTag> BlockedPatterns;
	};
	const FCase Cases[] = {
		{ TEXT("Attacking"), TEXT("Phase1"), FVector2D(1100.f, 0.f), EReach::Attack },
		{ TEXT("Turn"), TEXT("Turn"), FVector2D(0.f, 1200.f), EReach::Awake },
		{ TEXT("Approach"), TEXT("Approach"), FVector2D(5000.f, 0.f), EReach::Awake },
		{ TEXT("Recover"), TEXT("Recover"), FVector2D(1100.f, 0.f), EReach::PatternEnd, { BFGameplayTags::Cooldown_Dragon_RightClawSwipe, BFGameplayTags::Cooldown_Dragon_LeftClawSwipe } },
		{ TEXT("Dead"), TEXT("Dead"), FVector2D(5000.f, 0.f), EReach::Dead },
		{ TEXT("Fireball and breath in flight"), TEXT("Awaken"), FVector2D(5000.f, 0.f), EReach::Fireball },
		{ TEXT("Hit window open"), TEXT("Awaken"), FVector2D(5000.f, 0.f), EReach::HitWindow }
	};
	const UBFBossProjectileDefinition* Fireball = LoadObject<UBFBossProjectileDefinition>(nullptr, FireballPath);
	const UBFBossProjectileDefinition* Breath = LoadObject<UBFBossProjectileDefinition>(nullptr, BreathPath);
	if (!TestNotNull(TEXT("The fireball definition loads"), Fireball) || !TestNotNull(TEXT("The breath definition loads"), Breath))
	{
		return false;
	}
	for (const FCase& Case : Cases)
	{
		FFlowScene Scene;
		if (!SpawnDummy(*this, Scene, FromDragon(Case.PlayerFromDragon.X, Case.PlayerFromDragon.Y)) || !SpawnDragon(*this, Scene))
		{
			return false;
		}
		UBFTagCooldownEffect::Apply(*Scene.DragonASC, BFGameplayTags::Cooldown_Dragon_LineBreath, CooldownSeconds);
		for (const FGameplayTag& Blocked : Case.BlockedPatterns)
		{
			UBFTagCooldownEffect::Apply(*Scene.DragonASC, Blocked, CooldownSeconds);
		}

		switch (Case.Reach)
		{
		case EReach::Attack:
			if (!StartAwake(*this, Scene))
			{
				return false;
			}
			TestTrue(FString::Printf(TEXT("%s: the dragon attacks before the retry"), Case.Name), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_Attack));
			break;
		case EReach::Awake:
			if (!StartAwake(*this, Scene))
			{
				return false;
			}
			break;
		case EReach::PatternEnd:
			if (!StartAwake(*this, Scene))
			{
				return false;
			}
			Scene.TickWhileIn(TEXT("RightClawAndBiteCombo"), 10.f);
			break;
		case EReach::Dead:
			Scene.Tree->StartLogic();
			Scene.Tick();
			SetHP(*Scene.DragonASC, 0.f);
			Scene.TickFor(1.f);
			break;
		case EReach::Fireball:
			Scene.Tree->StartLogic();
			Scene.Tick();
			DamageDragon(Scene);
			Scene.Tick();
			Scene.Dragon->FindComponentByClass<UBFBossProjectileComponent>()->LaunchOnce(Fireball, Scene.Dragon->GetMesh());
			Scene.Dragon->FindComponentByClass<UBFBossProjectileComponent>()->BeginEmitting(Breath, Scene.Dragon->GetMesh());
			break;
		case EReach::HitWindow:
		{
			Scene.Tree->StartLogic();
			Scene.Tick();
			DamageDragon(Scene);
			Scene.Tick();
			// Opened without an attack, so only the reset itself can close it.
			const UAnimInstance* AnimInstance = Scene.Dragon->GetMesh()->GetAnimInstance();
			const UAnimMontage* Playing = AnimInstance ? AnimInstance->GetCurrentActiveMontage() : nullptr;
			Scene.Dragon->FindComponentByClass<UBFHitSweepComponent>()->BeginHitWindow(Playing, 0.f, Playing ? Playing->GetPlayLength() : 1.f);
			break;
		}
		}
		if (Case.Reach != EReach::Dead)
		{
			DamageDragon(Scene);
		}
		// Moved and turned off its start, whether or not the state moved it.
		Scene.Dragon->SetActorLocationAndRotation(Scene.Dragon->GetActorLocation() + FVector(150.f, -120.f, 0.f), Scene.Dragon->GetActorRotation() + FRotator(0.f, 40.f, 0.f));
		// The dummy does not stand up with the retry, so it walks away by itself.
		Scene.Player->SetActorLocation(FromDragon(6000.f, 0.f));

		TestTrue(FString::Printf(TEXT("%s: the dragon is in %s before the retry (in %s)"), Case.Name, *Case.State.ToString(), *Scene.States()), Scene.IsIn(Case.State));
		TestTrue(FString::Printf(TEXT("%s: the dragon is hurt before the retry"), Case.Name), HP(*Scene.DragonASC) < MaxHP(*Scene.DragonASC));
		TestTrue(FString::Printf(TEXT("%s: the dragon has a cooldown before the retry"), Case.Name), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::Cooldown));
		TestFalse(FString::Printf(TEXT("%s: the dragon is off its start before the retry"), Case.Name), IsAtStart(*Scene.Dragon));
		TestTrue(FString::Printf(TEXT("%s: the dragon is engaged before the retry"), Case.Name), Scene.Dragon->GetCombat()->IsEngaged());
		if (Case.Reach == EReach::Dead)
		{
			TestTrue(TEXT("The dead dragon shows wounds before the retry"), ShownWounds(Scene) > 0.f);
			TestTrue(TEXT("The dead dragon's eyes lose their light before the retry"), ShownEyesOut(Scene) > 0.f);
		}
		if (Case.Reach == EReach::Fireball)
		{
			TestTrue(TEXT("A fireball flies before the retry"), Scene.Dragon->FindComponentByClass<UBFBossProjectileComponent>()->GetLiveProjectileCount() > 0);
		}
		if (Case.Reach == EReach::HitWindow)
		{
			TestTrue(TEXT("A hit window is open before the retry"), Scene.Dragon->FindComponentByClass<UBFHitSweepComponent>()->IsHitWindowActive());
		}

		Scene.Flow->StartRetry();
		TestEqual(FString::Printf(TEXT("%s: the retry counts 1"), Case.Name), Scene.Flow->GetRetryCount(), 1);
		ExpectDragonReset(*this, Scene, Case.Name);
		ExpectDormantAtStart(*this, Scene, Case.Name, DormantWatchSeconds);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

bool FBFRetryAwakensAgainTest::RunTest(const FString& Parameters)
{
	using namespace BFFightFlowTestData;

	FFlowScene Scene;
	const float AwakenDistance = LoadObject<UBFBossCombatSettings>(nullptr, CombatSettingsPath)->AwakenDistance;
	const FVector Far = FromDragon(AwakenDistance + 2000.f, 0.f);
	if (!SpawnDummy(*this, Scene, Far) || !SpawnDragon(*this, Scene) || !StartAwake(*this, Scene, true))
	{
		return false;
	}
	const auto ExpectAwakens = [this, &Scene](const TCHAR* Case)
	{
		TestTrue(FString::Printf(TEXT("%s: the dragon wakes (in %s)"), Case, *Scene.States()), Scene.IsIn(TEXT("Awaken")));
		const UAnimInstance* AnimInstance = Scene.Dragon->GetMesh()->GetAnimInstance();
		const UAnimMontage* Playing = AnimInstance ? AnimInstance->GetCurrentActiveMontage() : nullptr;
		TestEqual(FString::Printf(TEXT("%s: the awakening plays again"), Case), GetNameSafe(Playing), FString(AwakenMontageName));
		TestFalse(FString::Printf(TEXT("%s: the roar cooldown waits for the awakening to end"), Case), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::Cooldown_Dragon_Roar));
		const float Seconds = Scene.TickWhileIn(TEXT("Awaken"), AwakenMaxSeconds);
		TestTrue(FString::Printf(TEXT("%s: the awakening ends in Phase1 (%.2f s, in %s)"), Case, Seconds, *Scene.States()), Scene.IsIn(TEXT("Phase1")));
		TestTrue(FString::Printf(TEXT("%s: the finished awakening puts the roar on cooldown"), Case), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::Cooldown_Dragon_Roar));
	};

	Scene.Player->SetActorLocation(Far);
	Scene.Flow->StartRetry();
	ExpectDragonReset(*this, Scene, TEXT("Retry 1"));
	ExpectDormantAtStart(*this, Scene, TEXT("Retry 1"), DormantWatchSeconds);
	Scene.Player->SetActorLocation(FromDragon(AwakenDistance - 100.f, 0.f));
	Scene.Tick();
	Scene.Tick();
	ExpectAwakens(TEXT("Retry 1, by distance"));

	Scene.Player->SetActorLocation(Far);
	Scene.Flow->StartRetry();
	TestEqual(TEXT("The second retry counts 2"), Scene.Flow->GetRetryCount(), 2);
	ExpectDragonReset(*this, Scene, TEXT("Retry 2"));
	ExpectDormantAtStart(*this, Scene, TEXT("Retry 2"), DormantWatchSeconds);
	DamageDragon(Scene);
	Scene.Tick();
	ExpectAwakens(TEXT("Retry 2, by damage"));

	// Spec Q-032 AC4: the time without an attack starts from 0 when the retried dragon is awake. The player is close through the whole
	// awakening and until the roar, in front where no attack fits.
	Scene.Player->SetActorLocation(Far);
	Scene.Flow->StartRetry();
	ExpectDragonReset(*this, Scene, TEXT("Retry 3"));
	const auto StayClose = [&Scene]()
	{
		constexpr float CloseDistance = 600.f;
		const FVector Location = Scene.Dragon->GetActorLocation() + Scene.Dragon->GetActorForwardVector() * CloseDistance;
		Scene.Player->SetActorLocation(FVector(Location.X, Location.Y, Scene.Player->GetActorLocation().Z));
	};
	StayClose();
	Scene.Tick();
	Scene.Tick();
	TestTrue(FString::Printf(TEXT("Retry 3: the close player wakes the dragon (in %s)"), *Scene.States()), Scene.IsIn(TEXT("Awaken")));

	Scene.Flow->StartRetry();
	ExpectDragonReset(*this, Scene, TEXT("Retry 4, during the awakening"));
	StayClose();
	Scene.Tick();
	Scene.Tick();
	TestTrue(FString::Printf(TEXT("Retry 4: the close player wakes the dragon (in %s)"), *Scene.States()), Scene.IsIn(TEXT("Awaken")));
	for (float Seconds = 0.f; Scene.IsIn(TEXT("Awaken")) && Seconds < AwakenMaxSeconds; Seconds += TickSeconds)
	{
		StayClose();
		Scene.Tick();
	}
	constexpr float NoAttackSeconds = 8.f;
	constexpr float WatchSeconds = 11.f;
	float RoarSeconds = 0.f;
	while (!Scene.IsIn(TEXT("Attack")) && RoarSeconds < WatchSeconds)
	{
		StayClose();
		Scene.Tick();
		RoarSeconds += TickSeconds;
	}
	TestTrue(FString::Printf(TEXT("Retry 4: the awake dragon roars after %.1f s without an attack and not before (%.2f s, in %s)"), NoAttackSeconds, RoarSeconds, *Scene.States()),
		Scene.IsIn(TEXT("RoarWhenIdle")) && RoarSeconds >= NoAttackSeconds - 2.f * TickSeconds);
	TestTrue(TEXT("The fighting dragon is engaged"), Scene.Dragon->GetCombat()->IsEngaged());
	TestEqual(TEXT("Frames in which a state tag is missing, doubled or left over"), Scene.StateTagMismatches, 0);
	Scene.Tree->StopLogic(TEXT("Test end"));
	// Its health bar goes. Only the review stand-in (SetEngagedWithoutTree) keeps it, and that is off here.
	TestFalse(TEXT("A dragon whose tree does not run is not engaged"), Scene.Dragon->GetCombat()->IsEngaged());
	return true;
}

#endif
