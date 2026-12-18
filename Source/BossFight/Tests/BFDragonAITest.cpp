#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFTagCooldownEffect.h"
#include "Algo/Find.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossCombatSettings.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StateTreeAIComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffect.h"
#include "Tests/BFTestWorld.h"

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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonNoTargetTest, "BossFight.Dragon.AI.NoTargetWaits",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonAITestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const CombatSettingsPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Combat.DA_Dragon_Combat");
	const TCHAR* const DeathMontagePath = TEXT("/Game/_BossFight/Dragon/Montages/AM_Dragon_Death.AM_Dragon_Death");
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float PlayerHP = 100000.f;

	struct FDragonAIScene
	{
		ABFBossCharacter* Dragon = nullptr;
		ABFTrainingDummy* Player = nullptr;
		UAbilitySystemComponent* DragonASC = nullptr;
		UStateTreeAIComponent* Tree = nullptr;

		bool IsIn(FName State) const { return Tree->GetActiveStateNames().Contains(State); }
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

	FBFTestWorld World;
	FDragonAIScene Scene;
	if (!SpawnPlayer(*this, World, FVector(-1400.f, 0.f, 0.f), Scene) || !SpawnDragon(*this, World, Scene))
	{
		return false;
	}
	if (!StartAwake(*this, World, Scene))
	{
		return false;
	}
	TestTrue(FString::Printf(TEXT("A player behind makes the dragon pick TailSwipeDouble (in %s)"), *Scene.States()), Scene.IsIn(TEXT("TailSwipeDouble")));
	Scene.Tree->StopLogic(TEXT("Test end"));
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

#endif
