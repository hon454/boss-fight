#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "BossFight.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFLockOnComponent.h"
#include "Combat/BFLockOnSettings.h"
#include "Components/StateTreeAIComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "Framework/Docking/TabManager.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffect.h"
#include "HAL/PlatformTime.h"
#include "Input/BFInputConfig.h"
#include "InputAction.h"
#include "Player/BFFightFlowSubsystem.h"
#include "Tests/AutomationCommon.h"
#include "Tests/BFTestLockOnTarget.h"
#include "UObject/Package.h"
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

// What a death can leave on the player (Q-012): put on before the kill and looked for after the retry. The keys are held through
// Enhanced Input injection, so the presses reach the player's own bindings as a held key does.
namespace BFSmokeTestLeftover
{
	using namespace BFSmokeTestData;

	constexpr float HoldTimeout = 5.f;
	constexpr float LockOnTimeout = 5.f;
	constexpr float WaitTimeout = 10.f;
	// World time the player stays clean after the retry with the keys still held (AC4 of Q-012).
	constexpr double StillCleanSeconds = 1.0;
	// Outlasts the death sequence, so only a retry that removes it clears it.
	constexpr float LeftoverEffectSeconds = 60.f;
	// The lock-on target stands this far ahead of where the player dies, toward the dragon. The dragon is out of lock-on reach from
	// the player start, and a lock that the distance breaks would hide a death that leaves the lock on.
	constexpr float TargetAhead = 800.f;
	constexpr float TargetHeight = 100.f;
	// Sideways, so the held stick does not walk the player toward the dragon.
	const FVector2D MoveRight(1.f, 0.f);

	struct FState
	{
		TWeakObjectPtr<const UInputAction> GuardAction;
		TWeakObjectPtr<const UInputAction> DodgeAction;
		TWeakObjectPtr<const UInputAction> MoveAction;
		TWeakObjectPtr<AActor> LockOnTarget;
		FGameplayTagContainer StartTags;
		TArray<FActiveGameplayEffectHandle> StartEffects;
		FActiveGameplayEffectHandle LeftoverEffect;
		double CleanSince = 0.0;
		uint64 ReleasedFrame = 0;
	};

	UEnhancedInputLocalPlayerSubsystem* FindInput(const ABFPlayerCharacter& Player)
	{
		const APlayerController* Controller = Cast<APlayerController>(Player.GetController());
		const ULocalPlayer* LocalPlayer = Controller ? Controller->GetLocalPlayer() : nullptr;
		return LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	}

	const UInputAction* FindAbilityAction(const UBFInputConfig& Config, const FGameplayTag& InputTag)
	{
		for (const FBFInputTagMapping& Mapping : Config.AbilityInputMappings)
		{
			if (Mapping.InputTag.MatchesTagExact(InputTag))
			{
				return Mapping.InputAction;
			}
		}
		return nullptr;
	}

	void Hold(UEnhancedInputLocalPlayerSubsystem& Input, const TWeakObjectPtr<const UInputAction>& Action, FInputActionValue Value)
	{
		if (const UInputAction* Resolved = Action.Get())
		{
			Input.StartContinuousInputInjectionForAction(Resolved, Value, {}, {});
		}
	}

	void Release(UEnhancedInputLocalPlayerSubsystem& Input, const TWeakObjectPtr<const UInputAction>& Action)
	{
		if (const UInputAction* Resolved = Action.Get())
		{
			Input.StopContinuousInputInjectionForAction(Resolved);
		}
	}

	bool IsHeld(const ABFPlayerCharacter& Player, const TWeakObjectPtr<const UInputAction>& Action)
	{
		const UEnhancedInputLocalPlayerSubsystem* Input = FindInput(Player);
		return Input && Action.IsValid() && Input->HasContinuousInputInjectionForAction(Action.Get());
	}

	TArray<FActiveGameplayEffectHandle> ActiveEffects(const UAbilitySystemComponent& ASC)
	{
		return ASC.GetActiveEffects(FGameplayEffectQuery());
	}

	FString DescribeEffects(const UAbilitySystemComponent& ASC, TConstArrayView<FActiveGameplayEffectHandle> Handles)
	{
		return FString::JoinBy(Handles, TEXT(", "), [&ASC](const FActiveGameplayEffectHandle& Handle)
		{
			const FActiveGameplayEffect* Effect = ASC.GetActiveGameplayEffect(Handle);
			return Effect ? FString::Printf(TEXT("%s(%.1fs)"), *GetNameSafe(Effect->Spec.Def), Effect->GetDuration()) : FString(TEXT("(gone)"));
		});
	}

	// The effects active now that were not active before the setup.
	TArray<FActiveGameplayEffectHandle> EffectsSinceStart(const UAbilitySystemComponent& ASC, const FState& State)
	{
		return ActiveEffects(ASC).FilterByPredicate([&State](const FActiveGameplayEffectHandle& Handle) { return !State.StartEffects.Contains(Handle); });
	}

	FString Describe(const ABFPlayerCharacter& Player, const FState& State)
	{
		const UBFAbilitySystemComponent& ASC = *Player.GetBFAbilitySystemComponent();
		FGameplayTagContainer Tags;
		ASC.GetOwnedGameplayTags(Tags);
		const TOptional<FBFBufferedInput>& Buffered = ASC.GetBufferedInput();
		return FString::Printf(TEXT("tags=[%s] effects_since_start=[%s] buffered=%s lock_on=%s held_guard=%d held_dodge=%d held_move=%d"), *Tags.ToStringSimple(),
			*DescribeEffects(ASC, EffectsSinceStart(ASC, State)), Buffered.IsSet() ? *Buffered->InputTag.ToString() : TEXT("none"),
			Player.GetLockOn()->IsLockedOn() ? *GetNameSafe(Player.GetLockOn()->GetTarget()) : TEXT("none"), IsHeld(Player, State.GuardAction) ? 1 : 0,
			IsHeld(Player, State.DodgeAction) ? 1 : 0, IsHeld(Player, State.MoveAction) ? 1 : 0);
	}

	bool Has(const FRun& Run, const FGameplayTag& Tag)
	{
		const ABFPlayerCharacter* Player = Run.Player.Get();
		return Player && Player->GetAbilitySystemComponent()->HasMatchingGameplayTag(Tag);
	}

	// Stands the player where it will die, facing a lock-on target put up ahead, records what a clean player has, and starts holding
	// the dodge key with the stick, so the long press sprints.
	bool StartHolding(FAutomationTestBase& Test, FRun& Run, FState& State)
	{
		ABFPlayerCharacter* Player = Run.Player.Get();
		UEnhancedInputLocalPlayerSubsystem* Input = Player ? FindInput(*Player) : nullptr;
		if (!Test.TestNotNull(TEXT("The player is there for the leftover setup"), Player) || !Test.TestNotNull(TEXT("The player has an Enhanced Input subsystem"), Input)
			|| !Test.TestNotNull(TEXT("The player has an input config"), Player->InputConfig.Get())
			|| !Test.TestNotNull(TEXT("The player has lock-on settings"), Player->GetLockOn()->Settings.Get()))
		{
			return false;
		}
		State.GuardAction = FindAbilityAction(*Player->InputConfig, BFGameplayTags::InputTag_Guard);
		State.DodgeAction = FindAbilityAction(*Player->InputConfig, BFGameplayTags::InputTag_Dodge);
		State.MoveAction = Player->InputConfig->FindNativeInputAction(BFGameplayTags::InputTag_Move);
		if (!Test.TestTrue(TEXT("The input config has the guard, dodge and move actions"), State.GuardAction.IsValid() && State.DodgeAction.IsValid() && State.MoveAction.IsValid()))
		{
			return false;
		}

		const FVector DeathSpot = Run.PlayerStartLocation + PlayerDisplacement;
		const FVector Ahead = (Run.DragonStartLocation - Run.PlayerStartLocation).GetSafeNormal2D();
		const FVector TargetLocation = DeathSpot + Ahead * TargetAhead + FVector(0.f, 0.f, TargetHeight);
		State.LockOnTarget = ABFTestLockOnTarget::SpawnTestTarget(Run.World.Get(), nullptr, FTransform(TargetLocation), { NAME_None });
		const UBFLockOnSettings& LockOnSettings = *Player->GetLockOn()->Settings;
		const float FromStart = FVector::Dist(Run.PlayerStartLocation, TargetLocation);
		if (!Test.TestNotNull(TEXT("The lock-on target spawns"), State.LockOnTarget.Get())
			|| !Test.TestTrue(FString::Printf(TEXT("The lock-on target is in lock-on reach of the death spot (%.0f cm, reach %.0f)"), FVector::Dist(DeathSpot, TargetLocation),
				LockOnSettings.MaxDistance), FVector::Dist(DeathSpot, TargetLocation) < LockOnSettings.MaxDistance)
			|| !Test.TestTrue(FString::Printf(TEXT("The lock-on target is inside the break distance from the player start (%.0f cm, break %.0f)"), FromStart,
				LockOnSettings.BreakDistance), FromStart < LockOnSettings.BreakDistance))
		{
			return false;
		}
		const FRotator Facing(0.f, Ahead.Rotation().Yaw, 0.f);
		Player->TeleportTo(DeathSpot, Facing, false, true);
		Player->GetController()->SetControlRotation(Facing);

		UAbilitySystemComponent& ASC = *Player->GetAbilitySystemComponent();
		ASC.GetOwnedGameplayTags(State.StartTags);
		State.StartEffects = ActiveEffects(ASC);
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke leftover setup target=%s target_from_start=%.1f break=%.1f start_effects=[%s] start %s"), *GetNameSafe(State.LockOnTarget.Get()),
			FromStart, LockOnSettings.BreakDistance, *DescribeEffects(ASC, State.StartEffects), *Describe(*Player, State));
		// The retry must keep these, so a check that they stay needs some to watch.
		if (!Test.TestFalse(TEXT("The player has startup effects running before the setup"), State.StartEffects.IsEmpty()))
		{
			return false;
		}

		Hold(*Input, State.MoveAction, FInputActionValue(MoveRight));
		Hold(*Input, State.DodgeAction, FInputActionValue(true));
		return true;
	}

	bool HoldGuard(FAutomationTestBase& Test, FRun& Run, FState& State)
	{
		ABFPlayerCharacter* Player = Run.Player.Get();
		UEnhancedInputLocalPlayerSubsystem* Input = Player ? FindInput(*Player) : nullptr;
		if (!Test.TestNotNull(TEXT("The player's input is there to hold the guard"), Input))
		{
			return false;
		}
		Hold(*Input, State.GuardAction, FInputActionValue(true));
		return true;
	}

	// Lock-on needs the camera to look at the target, which takes a frame or more after the control rotation turns.
	bool TryLockOn(const FRun& Run, const FState& State)
	{
		const ABFPlayerCharacter* Player = Run.Player.Get();
		UBFLockOnComponent* LockOn = Player ? Player->GetLockOn() : nullptr;
		if (LockOn && !LockOn->IsLockedOn())
		{
			LockOn->ToggleLockOn();
		}
		return LockOn && LockOn->IsLockedOn() && LockOn->GetTarget() == State.LockOnTarget.Get();
	}

	// In the kill's frame: an attack swings with the next press buffered, and an effect that outlasts the death runs. The guard and
	// dodge keys and the stick stay held.
	bool StartAttackAndEffect(FAutomationTestBase& Test, FRun& Run, FState& State)
	{
		ABFPlayerCharacter* Player = Run.Player.Get();
		if (!Test.TestNotNull(TEXT("The player is there to attack"), Player))
		{
			return false;
		}
		UBFAbilitySystemComponent& ASC = *Player->GetBFAbilitySystemComponent();
		UGameplayEffect* Effect = NewObject<UGameplayEffect>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UGameplayEffect::StaticClass(), TEXT("GE_Smoke_Leftover")));
		Effect->DurationPolicy = EGameplayEffectDurationType::HasDuration;
		Effect->DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(LeftoverEffectSeconds));
		State.LeftoverEffect = ASC.ApplyGameplayEffectToSelf(Effect, 1.f, ASC.MakeEffectContext());

		ASC.AbilityInputTagPressed(BFGameplayTags::InputTag_Attack_Light);
		ASC.AbilityInputTagReleased(BFGameplayTags::InputTag_Attack_Light);
		const bool bAttacking = ASC.HasMatchingGameplayTag(BFGameplayTags::State_Attack);
		ASC.AbilityInputTagPressed(BFGameplayTags::InputTag_Attack_Light);
		ASC.AbilityInputTagReleased(BFGameplayTags::InputTag_Attack_Light);

		UE_LOG(LogBossFight, Log, TEXT("BFSmoke leftover before death %s"), *Describe(*Player, State));
		// Each of these must be on, or the checks after the retry pass for nothing.
		return Test.TestTrue(TEXT("Before the death: the light attack swings (State.Attack)"), bAttacking)
			& Test.TestTrue(TEXT("Before the death: the second press waits in the input buffer"), ASC.GetBufferedInput().IsSet())
			& Test.TestTrue(TEXT("Before the death: the player is locked on"), Player->GetLockOn()->IsLockedOn())
			& Test.TestTrue(TEXT("Before the death: the leftover effect runs"), ASC.GetActiveGameplayEffect(State.LeftoverEffect) != nullptr)
			& Test.TestTrue(TEXT("Before the death: the guard, dodge and move inputs are held"), IsHeld(*Player, State.GuardAction) && IsHeld(*Player, State.DodgeAction)
				&& IsHeld(*Player, State.MoveAction));
	}

	// AC2 and AC3 of Q-012. The guard, dodge and move inputs are still held from before the death.
	bool ExpectClean(FAutomationTestBase& Test, const FRun& Run, const FState& State, const TCHAR* When)
	{
		const ABFPlayerCharacter* Player = Run.Player.Get();
		if (!Test.TestNotNull(FString::Printf(TEXT("%s: the player is there"), When), Player))
		{
			return false;
		}
		const UBFAbilitySystemComponent& ASC = *Player->GetBFAbilitySystemComponent();
		const auto What = [When](const FString& Text) { return FString::Printf(TEXT("%s: %s"), When, *Text); };
		FGameplayTagContainer Tags;
		ASC.GetOwnedGameplayTags(Tags);
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke leftover %s %s"), When, *Describe(*Player, State));

		Test.TestFalse(What(TEXT("no State.Dead")), Tags.HasTag(BFGameplayTags::State_Dead));
		Test.TestFalse(What(TEXT("no State.HitReact")), Tags.HasTag(BFGameplayTags::State_HitReact));
		Test.TestFalse(What(TEXT("no attack tag (State.Attack, hit, turn, cancel or input window)")), Tags.HasTag(BFGameplayTags::State_Attack)
			|| Tags.HasTag(BFGameplayTags::State_HitWindow) || Tags.HasTag(BFGameplayTags::State_TurnWindow) || Tags.HasTag(BFGameplayTags::State_CancelWindow)
			|| Tags.HasTag(BFGameplayTags::State_InputWindow));
		Test.TestTrue(What(FString::Printf(TEXT("the player owns the tags it had before the setup (owns [%s], had [%s])"), *Tags.ToStringSimple(), *State.StartTags.ToStringSimple())),
			Tags == State.StartTags);
		const TArray<FActiveGameplayEffectHandle> Extra = EffectsSinceStart(ASC, State);
		Test.TestTrue(What(FString::Printf(TEXT("no effect from before the death runs (extra [%s])"), *DescribeEffects(ASC, Extra))), Extra.IsEmpty());
		const TArray<FActiveGameplayEffectHandle> LostStartEffects = State.StartEffects.FilterByPredicate([&ASC](const FActiveGameplayEffectHandle& Handle)
		{
			return ASC.GetActiveGameplayEffect(Handle) == nullptr;
		});
		Test.TestTrue(What(FString::Printf(TEXT("every effect running before the setup still runs (%d of %d lost)"), LostStartEffects.Num(), State.StartEffects.Num())),
			LostStartEffects.IsEmpty());
		Test.TestTrue(What(TEXT("the input buffer is empty")), !ASC.GetBufferedInput().IsSet());
		Test.TestFalse(What(TEXT("lock-on is off")), Player->GetLockOn()->IsLockedOn() || Tags.HasTag(BFGameplayTags::State_LockOn));
		Test.TestFalse(What(TEXT("the guard key held through the death does not raise the guard")), Tags.HasTag(BFGameplayTags::State_Guard));
		Test.TestFalse(What(TEXT("the dodge key held through the death does not sprint")), Tags.HasTag(BFGameplayTags::State_Sprint));
		return Test.TestTrue(What(TEXT("the guard, dodge and move inputs are still held")), IsHeld(*Player, State.GuardAction) && IsHeld(*Player, State.DodgeAction)
			&& IsHeld(*Player, State.MoveAction));
	}

	bool ReleaseAll(FAutomationTestBase& Test, FRun& Run, FState& State)
	{
		ABFPlayerCharacter* Player = Run.Player.Get();
		UEnhancedInputLocalPlayerSubsystem* Input = Player ? FindInput(*Player) : nullptr;
		if (!Test.TestNotNull(TEXT("The player's input is there to let go"), Input))
		{
			return false;
		}
		Release(*Input, State.GuardAction);
		Release(*Input, State.DodgeAction);
		Release(*Input, State.MoveAction);
		State.ReleasedFrame = GFrameCounter;
		return true;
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

	// Q-012: the player dies holding the guard and dodge keys and the stick, locked on, mid-attack with a press buffered, under an
	// effect that outlasts the death. Each is checked on before the kill.
	TSharedRef<BFSmokeTestLeftover::FState> Leftover = MakeShared<BFSmokeTestLeftover::FState>();
	AddStep(Run, [this, Run, Leftover]() { return BFSmokeTestLeftover::StartHolding(*this, *Run, *Leftover); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the held dodge key sprints"), BFSmokeTestLeftover::HoldTimeout, [Run]()
	{
		return BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Sprint);
	}));
	AddStep(Run, [this, Run, Leftover]() { return BFSmokeTestLeftover::HoldGuard(*this, *Run, *Leftover); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the held guard key raises the guard"), BFSmokeTestLeftover::HoldTimeout, [Run]()
	{
		return BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Guard);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the player locks on to the target"), BFSmokeTestLeftover::LockOnTimeout, [Run, Leftover]()
	{
		return BFSmokeTestLeftover::TryLockOn(*Run, *Leftover);
	}));
	AddStep(Run, [this, Run, Leftover]() { return BFSmokeTestLeftover::StartAttackAndEffect(*this, *Run, *Leftover); });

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

	// Q-012 AC2, AC3: nothing from before the death is on the player, and the keys held through the death do nothing.
	AddStep(Run, [this, Run, Leftover]()
	{
		Leftover->CleanSince = Run->World.IsValid() ? Run->World->GetTimeSeconds() : 0.0;
		return BFSmokeTestLeftover::ExpectClean(*this, *Run, *Leftover, TEXT("Right after the retry"));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("1 s of world time after the retry"), BFSmokeTestLeftover::WaitTimeout, [Run, Leftover]()
	{
		return Run->World.IsValid() && Run->World->GetTimeSeconds() - Leftover->CleanSince >= BFSmokeTestLeftover::StillCleanSeconds;
	}));
	// Q-012 AC4: a second later the run still stands where the retry left it, with the keys still held.
	AddStep(Run, [this, Run, Leftover]()
	{
		const ABFPlayerCharacter* Player = Run->Player.Get();
		const UWorld* World = Run->World.Get();
		const UBFFightFlowSubsystem* Flow = World ? World->GetSubsystem<UBFFightFlowSubsystem>() : nullptr;
		if (!TestNotNull(TEXT("1 s after the retry: the player is there"), Player))
		{
			return false;
		}
		TestFalse(TEXT("1 s after the retry: the player is alive (no State.Dead)"), Player->GetAbilitySystemComponent()->HasMatchingGameplayTag(BFGameplayTags::State_Dead));
		TestEqual(TEXT("1 s after the retry: retry count"), Flow ? Flow->GetRetryCount() : -1, 1);
		TestTrue(FString::Printf(TEXT("1 s after the retry: the dragon sleeps in Dormant (in %s)"), *DragonStates(*Run)), IsDragonIn(*Run, DormantState));
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke 1 s after retry world_seconds=%.3f retries=%d dragon_states=%s"), World ? World->GetTimeSeconds() - Leftover->CleanSince : -1.0,
			Flow ? Flow->GetRetryCount() : -1, *DragonStates(*Run));
		return BFSmokeTestLeftover::ExpectClean(*this, *Run, *Leftover, TEXT("1 s after the retry"));
	});
	// Letting go and pressing the guard again raises it, so the held-key checks above did not pass because the input never arrived.
	AddStep(Run, [this, Run, Leftover]() { return BFSmokeTestLeftover::ReleaseAll(*this, *Run, *Leftover); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("two frames after letting go"), BFSmokeTestLeftover::WaitTimeout, [Leftover]()
	{
		return GFrameCounter >= Leftover->ReleasedFrame + 2;
	}));
	AddStep(Run, [this, Run, Leftover]() { return BFSmokeTestLeftover::HoldGuard(*this, *Run, *Leftover); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the guard pressed again after the retry rises"), BFSmokeTestLeftover::HoldTimeout, [Run]()
	{
		return BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Guard);
	}));
	AddStep(Run, [this, Run, Leftover]()
	{
		if (AActor* Target = Leftover->LockOnTarget.Get())
		{
			Target->Destroy();
		}
		return BFSmokeTestLeftover::ReleaseAll(*this, *Run, *Leftover);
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
