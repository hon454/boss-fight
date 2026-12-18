#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "BossFight.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Components/StateTreeAIComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Docking/TabManager.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffect.h"
#include "HAL/PlatformTime.h"
#include "Player/BFFightFlowSubsystem.h"
#include "Tests/AutomationCommon.h"
#include "Widgets/SWindow.h"

// One run of the fight on the real Arena map in PIE: start, death, retry. Later items add their stretch of the run (victory, title).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSmokeOneRunTest, "BossFight.Smoke.OneRun", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace BFSmokeTestData
{
	const TCHAR* const ArenaMap = TEXT("/Game/_BossFight/Maps/Arena");
	const TCHAR* const GameModeClassName = TEXT("BP_GameMode_C");
	const FName DormantState = TEXT("Dormant");
	const FName AwakenState = TEXT("Awaken");
	constexpr float LocationTolerance = 50.f;
	// Moves the player and the dragon off their starts before the death, so a retry that leaves either where it was fails.
	const FVector PlayerDisplacement(0.f, 600.f, 0.f);
	const FVector DragonDisplacement(0.f, 300.f, 0.f);
	// Wall-clock limits, well above the death sequence and the retry delay, so only a stuck run times out.
	constexpr float StateTimeout = 10.f;
	constexpr float DeathTimeout = 5.f;
	constexpr float RetryTimeout = 20.f;
	constexpr float EndPlayTimeout = 20.f;

	struct FRun
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ABFPlayerCharacter> Player;
		TWeakObjectPtr<ABFBossCharacter> Dragon;
		FVector PlayerStartLocation = FVector::ZeroVector;
		FVector DragonStartLocation = FVector::ZeroVector;
		double StartedAt = 0.0;
		double KilledAt = 0.0;
		bool bFailed = false;
	};

	UWorld* FindPIEWorld()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::PIE && Context.World())
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	// Asks the editor to end PIE the way the close button of the PIE window does. The editor's override on that window only requests
	// the end (UEditorEngine::RequestEndPlayMap), and the viewport stays attached until the session ends at the next tick. The Exit
	// console command detaches the viewport first, and the player's camera then ticks one frame without a player controller (an
	// engine ensure in GameplayCameras).
	bool RequestClosePIEWindow(FString& OutError)
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType != EWorldType::PIE || !Context.World())
			{
				continue;
			}
			const TSharedPtr<SWindow> Window = Context.GameViewport ? Context.GameViewport->GetWindow() : nullptr;
			if (!Window)
			{
				OutError = TEXT("The PIE world has no window to close");
				return false;
			}
			if (Window == FGlobalTabmanager::Get()->GetRootWindow())
			{
				OutError = TEXT("PIE runs inside the editor's main window, which this test must not close; it needs PIE in its own window");
				return false;
			}
			UE_LOG(LogBossFight, Log, TEXT("BFSmoke closing PIE window title='%s'"), *Window->GetTitle().ToString());
			Window->RequestDestroyWindow();
			return true;
		}
		OutError = TEXT("No PIE world to end");
		return false;
	}

	float HP(const UAbilitySystemComponent& ASC) { return ASC.GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()); }
	float MaxHP(const UAbilitySystemComponent& ASC) { return ASC.GetNumericAttribute(UBFCombatAttributeSet::GetMaxHPAttribute()); }

	void SetHP(UAbilitySystemComponent& ASC, float Value)
	{
		UGameplayEffect* Effect = NewObject<UGameplayEffect>();
		Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
		FGameplayModifierInfo& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = UBFCombatAttributeSet::GetHPAttribute();
		Modifier.ModifierOp = EGameplayModOp::Override;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(Value));
		ASC.ApplyGameplayEffectToSelf(Effect, 1.f, ASC.MakeEffectContext());
	}

	bool IsDragonIn(const FRun& Run, FName State)
	{
		const ABFBossCharacter* Dragon = Run.Dragon.Get();
		const UStateTreeAIComponent* Tree = Dragon ? Dragon->GetStateTreeAI() : nullptr;
		return Tree && Tree->GetActiveStateNames().Contains(State);
	}

	FString DragonStates(const FRun& Run)
	{
		const ABFBossCharacter* Dragon = Run.Dragon.Get();
		const UStateTreeAIComponent* Tree = Dragon ? Dragon->GetStateTreeAI() : nullptr;
		return Tree ? FString::JoinBy(Tree->GetActiveStateNames(), TEXT("/"), [](FName Name) { return Name.ToString(); }) : TEXT("(no tree)");
	}

	// Waits until Condition holds. On timeout the test fails and the later steps skip, but the PIE still ends.
	class FWaitFor : public IAutomationLatentCommand
	{
	public:
		FWaitFor(FAutomationTestBase& InTest, TSharedRef<FRun> InRun, FString InWhat, float InTimeout, TFunction<bool()> InCondition)
			: Test(InTest), Run(InRun), What(MoveTemp(InWhat)), Timeout(InTimeout), Condition(MoveTemp(InCondition))
		{
		}

		virtual bool Update() override
		{
			if (Run->bFailed)
			{
				return true;
			}
			if (Condition())
			{
				UE_LOG(LogBossFight, Log, TEXT("BFSmoke reached '%s' after %.2f s"), *What, GetCurrentRunTime());
				return true;
			}
			if (GetCurrentRunTime() > Timeout)
			{
				Test.AddError(FString::Printf(TEXT("Timed out after %.0f s waiting for: %s (dragon in %s)"), Timeout, *What, *DragonStates(*Run)));
				Run->bFailed = true;
				return true;
			}
			return false;
		}

	private:
		FAutomationTestBase& Test;
		TSharedRef<FRun> Run;
		FString What;
		float Timeout;
		TFunction<bool()> Condition;
	};

	// Runs Step once unless an earlier step failed. Step returns false to fail the run.
	void AddStep(TSharedRef<FRun> Run, TFunction<bool()> Step)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Run, Step = MoveTemp(Step)]()
		{
			if (!Run->bFailed && !Step())
			{
				Run->bFailed = true;
			}
			return true;
		}));
	}
}

bool FBFSmokeOneRunTest::RunTest(const FString& Parameters)
{
	using namespace BFSmokeTestData;

	TSharedRef<FRun> Run = MakeShared<FRun>();
	Run->StartedAt = FPlatformTime::Seconds();
	UE_LOG(LogBossFight, Log, TEXT("BFSmoke begin map=%s"), ArenaMap);

	// Loads the map in the editor and starts PIE; the queued commands wait until the match has started.
	if (!TestTrue(TEXT("The Arena map opens"), AutomationOpenMap(ArenaMap)))
	{
		return false;
	}

	// AC1: the real map, its game mode, the player character under the player controller, one dragon.
	AddStep(Run, [this, Run]()
	{
		UWorld* World = FindPIEWorld();
		if (!TestNotNull(TEXT("A PIE world runs"), World))
		{
			return false;
		}
		Run->World = World;
		const FString MapPackage = UWorld::StripPIEPrefixFromPackageName(World->GetOutermost()->GetName(), World->StreamingLevelsPrefix);
		TestEqual(TEXT("The PIE world is the Arena map"), MapPackage, FString(ArenaMap));

		AGameModeBase* GameMode = World->GetAuthGameMode();
		TestEqual(TEXT("Game mode class"), GameMode ? GameMode->GetClass()->GetName() : FString(TEXT("(none)")), FString(GameModeClassName));

		APlayerController* Controller = World->GetFirstPlayerController();
		ABFPlayerCharacter* Player = Controller ? Cast<ABFPlayerCharacter>(Controller->GetPawn()) : nullptr;
		if (!TestNotNull(TEXT("The player controller possesses the player character"), Player))
		{
			return false;
		}
		Run->Player = Player;
		const AActor* PlayerStart = GameMode ? GameMode->FindPlayerStart(Controller) : nullptr;
		if (!TestNotNull(TEXT("The map has a player start"), PlayerStart))
		{
			return false;
		}
		Run->PlayerStartLocation = PlayerStart->GetActorLocation();

		TArray<ABFBossCharacter*> Bosses;
		for (TActorIterator<ABFBossCharacter> It(World); It; ++It)
		{
			Bosses.Add(*It);
		}
		if (!TestEqual(TEXT("Boss count"), Bosses.Num(), 1))
		{
			return false;
		}
		Run->Dragon = Bosses[0];
		Run->DragonStartLocation = Bosses[0]->GetActorLocation();
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke started world=%s game_mode=%s player=%s player_start=%s dragon=%s dragon_location=%s dragon_states=%s"),
			*World->GetName(), *GetNameSafe(GameMode ? GameMode->GetClass() : nullptr), *Player->GetName(), *Run->PlayerStartLocation.ToCompactString(),
			*Bosses[0]->GetName(), *Run->DragonStartLocation.ToCompactString(), *DragonStates(*Run));
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the dragon sleeps in Dormant at the start"), StateTimeout, [Run]() { return IsDragonIn(*Run, DormantState); }));

	// Moves the run off its start, so the retry has something to put back: the player stands away with no Flask, the dragon stands
	// away and is hurt.
	// Then kills the player the way bf.Cheat.KillPlayer does, through the cheat itself.
	AddStep(Run, [this, Run]()
	{
		ABFPlayerCharacter* Player = Run->Player.Get();
		ABFBossCharacter* Dragon = Run->Dragon.Get();
		if (!TestNotNull(TEXT("The player is still there before the death"), Player) || !TestNotNull(TEXT("The dragon is still there before the death"), Dragon))
		{
			return false;
		}
		UAbilitySystemComponent* PlayerASC = Player->GetAbilitySystemComponent();
		UAbilitySystemComponent* DragonASC = Dragon->GetAbilitySystemComponent();
		Player->TeleportTo(Run->PlayerStartLocation + PlayerDisplacement, Player->GetActorRotation(), false, true);
		PlayerASC->SetNumericAttributeBase(UBFPlayerAttributeSet::GetFlaskChargesAttribute(), 0.f);
		Dragon->SetActorLocation(Run->DragonStartLocation + DragonDisplacement, false, nullptr, ETeleportType::TeleportPhysics);
		SetHP(*DragonASC, MaxHP(*DragonASC) * 0.5f);
		const float PlayerMoved = FVector::Dist(Player->GetActorLocation(), Run->PlayerStartLocation);
		const float DragonMoved = FVector::Dist(Dragon->GetActorLocation(), Run->DragonStartLocation);
		const float Flask = PlayerASC->GetNumericAttribute(UBFPlayerAttributeSet::GetFlaskChargesAttribute());
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke before death player_moved=%.1f flask=%.0f dragon_moved=%.1f dragon_hp=%.2f/%.2f"), PlayerMoved, Flask, DragonMoved,
			HP(*DragonASC), MaxHP(*DragonASC));
		const bool bMovedOff = TestTrue(FString::Printf(TEXT("The player moved off the player start (by %.1f cm)"), PlayerMoved), PlayerMoved > LocationTolerance)
			& TestEqual(TEXT("The player's Flask charges before the death"), Flask, 0.f)
			& TestTrue(FString::Printf(TEXT("The dragon moved off its start (by %.1f cm)"), DragonMoved), DragonMoved > LocationTolerance)
			& TestTrue(TEXT("The dragon is hurt"), HP(*DragonASC) < MaxHP(*DragonASC));
		if (!bMovedOff)
		{
			return false;
		}

		Run->KilledAt = FPlatformTime::Seconds();
		GEngine->Exec(Run->World.Get(), TEXT("bf.Cheat.KillPlayer"));
		return TestEqual(TEXT("The player's HP after bf.Cheat.KillPlayer"), HP(*PlayerASC), 0.f);
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the player is dead"), DeathTimeout, [Run]()
	{
		const ABFPlayerCharacter* Player = Run->Player.Get();
		return Player && Player->GetAbilitySystemComponent()->HasMatchingGameplayTag(BFGameplayTags::State_Dead);
	}));
	// The damage wakes the dragon, so the retry has to put it back to sleep.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the hurt dragon wakes into Awaken"), StateTimeout, [Run]() { return IsDragonIn(*Run, AwakenState); }));

	// AC2: the death sequence plays out and the retry starts once.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the retry starts"), RetryTimeout, [Run]()
	{
		const UWorld* World = Run->World.Get();
		const UBFFightFlowSubsystem* Flow = World ? World->GetSubsystem<UBFFightFlowSubsystem>() : nullptr;
		return Flow && Flow->GetRetryCount() > 0;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the dragon sleeps in Dormant after the retry"), StateTimeout, [Run]() { return IsDragonIn(*Run, DormantState); }));
	AddStep(Run, [this, Run]()
	{
		UWorld* World = Run->World.Get();
		ABFPlayerCharacter* Player = Run->Player.Get();
		ABFBossCharacter* Dragon = Run->Dragon.Get();
		if (!TestNotNull(TEXT("The PIE world is still there after the retry"), World) || !TestNotNull(TEXT("The player is still there after the retry"), Player)
			|| !TestNotNull(TEXT("The dragon is still there after the retry"), Dragon))
		{
			return false;
		}
		const UBFFightFlowSubsystem* Flow = World->GetSubsystem<UBFFightFlowSubsystem>();
		TestEqual(TEXT("Retry count"), Flow ? Flow->GetRetryCount() : -1, 1);

		const APlayerController* Controller = World->GetFirstPlayerController();
		TestTrue(TEXT("The player controller still possesses the player character"), Controller && Controller->GetPawn() == Player);
		const UAbilitySystemComponent* PlayerASC = Player->GetAbilitySystemComponent();
		TestFalse(TEXT("The player is alive (no State.Dead)"), PlayerASC->HasMatchingGameplayTag(BFGameplayTags::State_Dead));
		TestTrue(TEXT("The player's max HP is above 0"), MaxHP(*PlayerASC) > 0.f);
		TestEqual(TEXT("The player's HP is full"), HP(*PlayerASC), MaxHP(*PlayerASC));
		const float Flask = PlayerASC->GetNumericAttribute(UBFPlayerAttributeSet::GetFlaskChargesAttribute());
		const float MaxFlask = PlayerASC->GetNumericAttribute(UBFPlayerAttributeSet::GetMaxFlaskChargesAttribute());
		TestTrue(TEXT("The player's max Flask charges are above 0"), MaxFlask > 0.f);
		TestEqual(TEXT("The player's Flask charges are full"), Flask, MaxFlask);
		const float PlayerOffset = FVector::Dist(Player->GetActorLocation(), Run->PlayerStartLocation);
		TestTrue(FString::Printf(TEXT("The player stands at the player start (off by %.1f cm, limit %.0f)"), PlayerOffset, LocationTolerance), PlayerOffset <= LocationTolerance);

		int32 BossCount = 0;
		for (TActorIterator<ABFBossCharacter> It(World); It; ++It)
		{
			++BossCount;
		}
		TestEqual(TEXT("Boss count after the retry"), BossCount, 1);
		const UAbilitySystemComponent* DragonASC = Dragon->GetAbilitySystemComponent();
		TestEqual(TEXT("The dragon's HP is full"), HP(*DragonASC), MaxHP(*DragonASC));
		TestTrue(FString::Printf(TEXT("The dragon sleeps in Dormant (in %s)"), *DragonStates(*Run)), IsDragonIn(*Run, DormantState));
		const float DragonOffset = FVector::Dist(Dragon->GetActorLocation(), Run->DragonStartLocation);
		TestTrue(FString::Printf(TEXT("The dragon stands at its start (off by %.1f cm, limit %.0f)"), DragonOffset, LocationTolerance), DragonOffset <= LocationTolerance);

		UE_LOG(LogBossFight, Log, TEXT("BFSmoke after retry retries=%d death_to_check=%.2f player_offset=%.1f player_hp=%.2f/%.2f flask=%.0f/%.0f dragon_offset=%.1f dragon_hp=%.2f/%.2f dragon_states=%s"),
			Flow ? Flow->GetRetryCount() : -1, FPlatformTime::Seconds() - Run->KilledAt, PlayerOffset, HP(*PlayerASC), MaxHP(*PlayerASC), Flask, MaxFlask, DragonOffset,
			HP(*DragonASC), MaxHP(*DragonASC), *DragonStates(*Run));
		return true;
	});

	// Ends PIE on every path, so the tests after this one do not find a PIE world.
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FString Error;
		if (!RequestClosePIEWindow(Error))
		{
			AddError(Error);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return FindPIEWorld() == nullptr; }, [this]()
	{
		AddError(TEXT("PIE did not end"));
		return true;
	}, EndPlayTimeout));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Run]()
	{
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke end failed=%d seconds=%.2f"), Run->bFailed || HasAnyErrors() ? 1 : 0, FPlatformTime::Seconds() - Run->StartedAt);
		return true;
	}));
	return true;
}

#endif
