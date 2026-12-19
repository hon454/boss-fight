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
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffect.h"
#include "HAL/IConsoleManager.h"
#include "Widgets/SViewport.h"
#include "HAL/PlatformTime.h"
#include "CommonGameViewportClient.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Input/BFInputConfig.h"
#include "InputAction.h"
#include "Player/BFFightFlowSubsystem.h"
#include "Tests/AutomationCommon.h"
#include "Tests/BFTestLockOnTarget.h"
#include "UI/BFHUD.h"
#include "UI/BFMenuLayer.h"
#include "UI/BFResultBannerViewModel.h"
#include "UI/BFResultMenuWidget.h"
#include "UI/BFResultSettings.h"
#include "UI/BFTextButton.h"
#include "UI/BFTitleHUD.h"
#include "UI/BFTitleScreenViewModel.h"
#include "UI/BFTitleScreenWidget.h"
#include "UI/BFTitleSettings.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "UObject/Package.h"
#include "Widgets/SWindow.h"

// One run of the game in PIE, from the real Title map: the title screen and its start button, then the fight on the real Arena map
// (start, death with its banner, retry, victory with its banner, the result menu and the retry from it), a second victory, the result
// menu's title button back to the Title map, and the title's quit button.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSmokeOneRunTest, "BossFight.Smoke.OneRun", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace BFSmokeTestData
{
	const TCHAR* const ArenaMap = TEXT("/Game/_BossFight/Maps/Arena");
	const TCHAR* const TitleMap = TEXT("/Game/_BossFight/Maps/Title/Title");
	const TCHAR* const TitleGameModeClassName = TEXT("BP_TitleGameMode_C");
	const TCHAR* const PlayerHUDWidgetClassName = TEXT("WBP_PlayerHUD_C");
	const FName GameNameWidgetName(TEXT("TextBlock_GameName"));
	const FString GameName(TEXT("BossFight"));
	const FString StartLabel(TEXT("시작"));
	const FString QuitLabel(TEXT("종료"));
	const FString TitleLabel(TEXT("타이틀로"));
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
	constexpr float TravelTimeout = 60.f;
	// World time the title stays up after the quit request, so a request that ends PIE fails.
	constexpr double StillUpAfterQuitSeconds = 0.5;
	const FString DeathText(TEXT("YOU DIED"));
	const FString VictoryText(TEXT("VICTORY ACHIEVED"));
	const FName BandWidgetName(TEXT("SizeBox_Band"));
	const FName BannerTextWidgetName(TEXT("TextBlock_Result"));
	// -nullrhi skips painting and ticking widgets. The menu stack lets a closed menu go from a widget tick, so without painting the result
	// menu never leaves the menu layer (2026-12-19, smoke run with the switch left on). The test paints widgets as a rendered game does.
	const TCHAR* const SkipHeadlessDrawingVariable = TEXT("Slate.SkipWidgetDrawingInHeadlessMode");

	struct FRun
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ABFPlayerCharacter> Player;
		TWeakObjectPtr<ABFBossCharacter> Dragon;
		FVector PlayerStartLocation = FVector::ZeroVector;
		FVector DragonStartLocation = FVector::ZeroVector;
		double StartedAt = 0.0;
		double KilledAt = 0.0;
		double DragonKilledAt = 0.0;
		// What the run saw when a banner left the screen.
		int32 RetriesWhenDeathBannerEnded = -1;
		bool bDeathBannerEndedOnItsOwn = false;
		int32 MenusWhenVictoryBannerEnded = -1;
		int32 QuitRequests = 0;
		double QuitRequestedAt = 0.0;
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

	FString MapOf(const UWorld& World)
	{
		return UWorld::StripPIEPrefixFromPackageName(World.GetOutermost()->GetName(), World.StreamingLevelsPrefix);
	}

	// The PIE world once it is Map and its match has begun, with a player controller.
	UWorld* FindStartedPIEWorld(const TCHAR* Map)
	{
		UWorld* World = FindPIEWorld();
		return World && MapOf(*World) == Map && World->HasBegunPlay() && World->GetFirstPlayerController() ? World : nullptr;
	}

	// In the editor CommonUI applies an activatable root's input config only while the PIE viewport is in the Slate focus path, and only
	// when the root becomes active (FActivatableTreeRoot::ApplyLeafmostNodeConfig). A player's PIE window has the focus when it opens; an
	// unattended run leaves it on the level editor. So the test focuses the PIE viewport and activates the menu layer again, as it would
	// have been activated in a focused window. Without the second activation the input mode stays All (2026-12-19 run). A packaged game
	// has no such check. Each map has its own layer, so this runs after every arrival.
	bool FocusViewportAndReactivateLayer(FAutomationTestBase& Test, UWorld& World, UBFMenuLayer* Layer)
	{
		UGameViewportClient* Viewport = World.GetGameViewport();
		const TSharedPtr<SViewport> ViewportWidget = Viewport ? Viewport->GetGameViewportWidget() : nullptr;
		if (!Test.TestNotNull(TEXT("The PIE viewport has its widget"), ViewportWidget.Get()) || !Test.TestNotNull(TEXT("The HUD made the menu layer"), Layer))
		{
			return false;
		}
		FSlateApplication::Get().SetAllUserFocus(ViewportWidget, EFocusCause::SetDirectly);
		Layer->DeactivateWidget();
		Layer->ActivateWidget();
		return true;
	}

	// Presses a key the way a player does, to the widget that has the player's keyboard focus.
	void PressKey(const APlayerController& Controller, const FKey& Key)
	{
		const uint32 SlateUser = Controller.GetLocalPlayer()->GetSlateUser()->GetUserIndex();
		const FKeyEvent Event(Key, FModifierKeysState(), SlateUser, false, 0, 0);
		FSlateApplication::Get().ProcessKeyDownEvent(Event);
		FSlateApplication::Get().ProcessKeyUpEvent(Event);
	}

	bool HasFocus(const UWidget* Widget, APlayerController* Controller)
	{
		return Widget && Controller && (Widget->HasUserFocus(Controller) || Widget->HasUserFocusedDescendants(Controller));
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

	APlayerController* FindController(const FRun& Run)
	{
		UWorld* World = Run.World.Get();
		return World ? World->GetFirstPlayerController() : nullptr;
	}

	ABFHUD* FindHUD(const FRun& Run)
	{
		const APlayerController* Controller = FindController(Run);
		return Controller ? Cast<ABFHUD>(Controller->GetHUD()) : nullptr;
	}

	const UBFFightFlowSubsystem* FindFlow(const FRun& Run)
	{
		const UWorld* World = Run.World.Get();
		return World ? World->GetSubsystem<UBFFightFlowSubsystem>() : nullptr;
	}

	int32 RetryCount(const FRun& Run)
	{
		const UBFFightFlowSubsystem* Flow = FindFlow(Run);
		return Flow ? Flow->GetRetryCount() : -1;
	}

	// The band of the banner widget is on screen: the widget is in the viewport and its band is visible with some opacity.
	bool IsBannerOnScreen(const FRun& Run)
	{
		const ABFHUD* HUD = FindHUD(Run);
		const UUserWidget* Banner = HUD ? HUD->GetResultBannerWidget() : nullptr;
		const UWidget* Band = Banner ? Banner->GetWidgetFromName(BandWidgetName) : nullptr;
		return Banner && Banner->IsInViewport() && Band && Band->IsVisible() && Band->GetRenderOpacity() > 0.f;
	}

	FString BannerText(const FRun& Run)
	{
		const ABFHUD* HUD = FindHUD(Run);
		const UUserWidget* Banner = HUD ? HUD->GetResultBannerWidget() : nullptr;
		const UTextBlock* Text = Banner ? Cast<UTextBlock>(Banner->GetWidgetFromName(BannerTextWidgetName)) : nullptr;
		return Text ? Text->GetText().ToString() : FString();
	}

	// The banner widget shows the data asset's values through its bindings. The widget's own preview values differ from them, so a value
	// that matches came through the binding.
	bool CheckBannerShowsSettings(FAutomationTestBase& Test, const FRun& Run, bool bVictory)
	{
		const ABFHUD* HUD = FindHUD(Run);
		const UUserWidget* Banner = HUD ? HUD->GetResultBannerWidget() : nullptr;
		const UBFResultSettings* Settings = HUD ? HUD->ResultSettings.Get() : nullptr;
		const UTextBlock* Text = Banner ? Cast<UTextBlock>(Banner->GetWidgetFromName(BannerTextWidgetName)) : nullptr;
		const USizeBox* Band = Banner ? Cast<USizeBox>(Banner->GetWidgetFromName(BandWidgetName)) : nullptr;
		if (!Test.TestNotNull(TEXT("The HUD has the result settings"), Settings) || !Test.TestNotNull(TEXT("The banner has its text block"), Text)
			|| !Test.TestNotNull(TEXT("The banner has its band size box"), Band))
		{
			return false;
		}
		const FBFResultBannerStyle& Style = bVictory ? Settings->VictoryBanner : Settings->DeathBanner;
		const FString Name = Style.Text.ToString();
		const float ExpectedHeight = Style.BandHeight * 1080.f;
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke banner bound text='%s' font_size=%.1f band_height=%.1f expected font_size=%.1f band_height=%.1f"), *Text->GetText().ToString(),
			Text->GetFont().Size, Band->GetHeightOverride(), Style.Font.Size, ExpectedHeight);
		const bool bText = Test.TestEqual(Name + TEXT(": the banner text is the data asset's"), Text->GetText().ToString(), Name);
		const bool bFont = Test.TestEqual(Name + TEXT(": the banner font size is the data asset's"), Text->GetFont().Size, Style.Font.Size);
		const bool bHeight = Test.TestEqual(Name + TEXT(": the band height is the data asset's"), Band->GetHeightOverride(), ExpectedHeight, 0.01f);
		return bText && bFont && bHeight;
	}

	UBFResultMenuWidget* FindResultMenu(const FRun& Run)
	{
		const ABFHUD* HUD = FindHUD(Run);
		const UBFMenuLayer* Layer = HUD ? HUD->GetMenuLayer() : nullptr;
		return Layer ? Cast<UBFResultMenuWidget>(Layer->GetTopMenu()) : nullptr;
	}

	int32 MenuCount(const FRun& Run)
	{
		const ABFHUD* HUD = FindHUD(Run);
		const UBFMenuLayer* Layer = HUD ? HUD->GetMenuLayer() : nullptr;
		return Layer ? Layer->GetMenuCount() : -1;
	}

	UCommonUIActionRouterBase* FindRouter(const FRun& Run)
	{
		const APlayerController* Controller = FindController(Run);
		return Controller ? ULocalPlayer::GetSubsystem<UCommonUIActionRouterBase>(Controller->GetLocalPlayer()) : nullptr;
	}

	FString InputModeName(const FRun& Run)
	{
		const UCommonUIActionRouterBase* Router = FindRouter(Run);
		return Router ? StaticEnum<ECommonInputMode>()->GetNameStringByValue(static_cast<int64>(Router->GetActiveInputMode())) : TEXT("(no router)");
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

	// The retry put the run back to its start (spec Q-004 AC; Q-005 AC3): the same world, the player at the player start with full HP and Flask, one
	// dragon at its start with full HP, asleep in Dormant.
	bool CheckRunReset(FAutomationTestBase& Test, const FRun& Run, int32 ExpectedRetries)
	{
		UWorld* World = Run.World.Get();
		ABFPlayerCharacter* Player = Run.Player.Get();
		ABFBossCharacter* Dragon = Run.Dragon.Get();
		if (!Test.TestNotNull(TEXT("The PIE world is still there after the retry"), World) || !Test.TestNotNull(TEXT("The player is still there after the retry"), Player)
			|| !Test.TestNotNull(TEXT("The dragon is still there after the retry"), Dragon))
		{
			return false;
		}
		const UBFFightFlowSubsystem* Flow = World->GetSubsystem<UBFFightFlowSubsystem>();
		Test.TestEqual(TEXT("Retry count"), Flow ? Flow->GetRetryCount() : -1, ExpectedRetries);

		const APlayerController* Controller = World->GetFirstPlayerController();
		Test.TestTrue(TEXT("The player controller still possesses the player character"), Controller && Controller->GetPawn() == Player);
		const UAbilitySystemComponent* PlayerASC = Player->GetAbilitySystemComponent();
		Test.TestFalse(TEXT("The player is alive (no State.Dead)"), PlayerASC->HasMatchingGameplayTag(BFGameplayTags::State_Dead));
		Test.TestTrue(TEXT("The player's max HP is above 0"), MaxHP(*PlayerASC) > 0.f);
		Test.TestEqual(TEXT("The player's HP is full"), HP(*PlayerASC), MaxHP(*PlayerASC));
		const float Flask = PlayerASC->GetNumericAttribute(UBFPlayerAttributeSet::GetFlaskChargesAttribute());
		const float MaxFlask = PlayerASC->GetNumericAttribute(UBFPlayerAttributeSet::GetMaxFlaskChargesAttribute());
		Test.TestTrue(TEXT("The player's max Flask charges are above 0"), MaxFlask > 0.f);
		Test.TestEqual(TEXT("The player's Flask charges are full"), Flask, MaxFlask);
		const float PlayerOffset = FVector::Dist(Player->GetActorLocation(), Run.PlayerStartLocation);
		Test.TestTrue(FString::Printf(TEXT("The player stands at the player start (off by %.1f cm, limit %.0f)"), PlayerOffset, LocationTolerance), PlayerOffset <= LocationTolerance);

		int32 BossCount = 0;
		for (TActorIterator<ABFBossCharacter> It(World); It; ++It)
		{
			++BossCount;
		}
		Test.TestEqual(TEXT("Boss count after the retry"), BossCount, 1);
		const UAbilitySystemComponent* DragonASC = Dragon->GetAbilitySystemComponent();
		Test.TestEqual(TEXT("The dragon's HP is full"), HP(*DragonASC), MaxHP(*DragonASC));
		Test.TestTrue(FString::Printf(TEXT("The dragon sleeps in Dormant (in %s)"), *DragonStates(Run)), IsDragonIn(Run, DormantState));
		const float DragonOffset = FVector::Dist(Dragon->GetActorLocation(), Run.DragonStartLocation);
		Test.TestTrue(FString::Printf(TEXT("The dragon stands at its start (off by %.1f cm, limit %.0f)"), DragonOffset, LocationTolerance), DragonOffset <= LocationTolerance);

		UE_LOG(LogBossFight, Log, TEXT("BFSmoke after retry retries=%d death_to_check=%.2f player_offset=%.1f player_hp=%.2f/%.2f flask=%.0f/%.0f dragon_offset=%.1f dragon_hp=%.2f/%.2f dragon_states=%s"),
			Flow ? Flow->GetRetryCount() : -1, FPlatformTime::Seconds() - Run.KilledAt, PlayerOffset, HP(*PlayerASC), MaxHP(*PlayerASC), Flask, MaxFlask, DragonOffset,
			HP(*DragonASC), MaxHP(*DragonASC), *DragonStates(Run));
		return true;
	}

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

// The title screen (Q-006): the Title map with no player character and no game HUD, the title screen on the menu layer, its texts from
// the data asset, and its buttons.
namespace BFSmokeTestTitle
{
	using namespace BFSmokeTestData;

	ABFTitleHUD* FindTitleHUD(const FRun& Run)
	{
		const APlayerController* Controller = FindController(Run);
		return Controller ? Cast<ABFTitleHUD>(Controller->GetHUD()) : nullptr;
	}

	UBFTitleScreenWidget* FindTitleScreen(const FRun& Run)
	{
		const UBFMenuLayer* Layer = ABFHUD::FindMenuLayer(FindController(Run));
		return Layer ? Cast<UBFTitleScreenWidget>(Layer->GetTopMenu()) : nullptr;
	}

	// The action router applies the title screen's input config and focus on its own tick after the layer activates.
	bool IsTitleScreenReady(const FRun& Run)
	{
		const UBFTitleScreenWidget* Screen = FindTitleScreen(Run);
		return Screen && Screen->IsActivated() && InputModeName(Run) == TEXT("Menu") && HasFocus(Screen->GetStartButton(), FindController(Run));
	}

	// AC1 of Q-006 on the started Title map. Points the run at the Title world.
	bool CheckTitle(FAutomationTestBase& Test, FRun& Run, const TCHAR* When)
	{
		const auto What = [When](const FString& Text) { return FString::Printf(TEXT("%s: %s"), When, *Text); };
		UWorld* World = FindPIEWorld();
		if (!Test.TestNotNull(What(TEXT("a PIE world runs")), World))
		{
			return false;
		}
		Run.World = World;
		Test.TestEqual(What(TEXT("the PIE world is the Title map")), MapOf(*World), FString(TitleMap));
		const AGameModeBase* GameMode = World->GetAuthGameMode();
		Test.TestEqual(What(TEXT("game mode class")), GameMode ? GameMode->GetClass()->GetName() : FString(TEXT("(none)")), FString(TitleGameModeClassName));
		APlayerController* Controller = World->GetFirstPlayerController();
		if (!Test.TestNotNull(What(TEXT("a player controller is there")), Controller))
		{
			return false;
		}

		int32 Pawns = 0;
		int32 PlayerCharacters = 0;
		for (TActorIterator<APawn> It(World); It; ++It)
		{
			++Pawns;
			PlayerCharacters += It->IsA<ABFPlayerCharacter>() ? 1 : 0;
		}
		Test.TestNull(What(TEXT("the player controller has no pawn")), Controller->GetPawn());
		Test.TestEqual(What(TEXT("player characters in the world")), PlayerCharacters, 0);
		Test.TestEqual(What(TEXT("pawns in the world (no spectator either)")), Pawns, 0);

		Test.TestNull(What(TEXT("there is no game HUD (ABFHUD)")), Cast<ABFHUD>(Controller->GetHUD()));
		TArray<UUserWidget*> Widgets;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, UUserWidget::StaticClass(), false);
		const int32 PlayerHUDWidgets = Widgets.FilterByPredicate([](const UUserWidget* Widget) { return Widget->GetClass()->GetName() == PlayerHUDWidgetClassName; }).Num();
		Test.TestEqual(What(TEXT("player HUD widgets (WBP_PlayerHUD)")), PlayerHUDWidgets, 0);
		const ABFTitleHUD* TitleHUD = FindTitleHUD(Run);
		UBFMenuLayer* Layer = ABFHUD::FindMenuLayer(Controller);
		const UBFTitleScreenWidget* Screen = FindTitleScreen(Run);
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke title %s world=%s game_mode=%s hud=%s pawns=%d player_characters=%d player_hud_widgets=%d layer=%s menus=%d screen=%s"), When,
			*World->GetName(), *GetNameSafe(GameMode ? GameMode->GetClass() : nullptr), *GetNameSafe(Controller->GetHUD()), Pawns, PlayerCharacters, PlayerHUDWidgets,
			*GetNameSafe(Layer), Layer ? Layer->GetMenuCount() : -1, *GetNameSafe(Screen));
		if (!Test.TestNotNull(What(TEXT("the HUD is the title's (ABFTitleHUD)")), TitleHUD)
			|| !Test.TestNotNull(What(TEXT("ABFHUD::FindMenuLayer finds the title HUD's menu layer")), Layer)
			|| !Test.TestNotNull(What(TEXT("the title screen is the top menu of the menu layer")), Screen))
		{
			return false;
		}
		Test.TestEqual(What(TEXT("menus on the menu layer")), Layer->GetMenuCount(), 1);
		return FocusViewportAndReactivateLayer(Test, *World, Layer);
	}

	// The screen shows the data asset's texts through its bindings. The widget's own preview texts differ from them.
	bool CheckTitleScreenShowsSettings(FAutomationTestBase& Test, const FRun& Run, const TCHAR* When)
	{
		const auto What = [When](const FString& Text) { return FString::Printf(TEXT("%s: %s"), When, *Text); };
		const ABFTitleHUD* TitleHUD = FindTitleHUD(Run);
		const UBFTitleSettings* Settings = TitleHUD ? TitleHUD->TitleSettings.Get() : nullptr;
		const UBFTitleScreenWidget* Screen = FindTitleScreen(Run);
		const UTextBlock* Name = Screen ? Cast<UTextBlock>(Screen->GetWidgetFromName(GameNameWidgetName)) : nullptr;
		if (!Test.TestNotNull(What(TEXT("the title HUD has the title settings")), Settings) || !Test.TestNotNull(What(TEXT("the title screen has its name text")), Name)
			|| !Test.TestNotNull(What(TEXT("the title screen has its start button")), Screen->GetStartButton())
			|| !Test.TestNotNull(What(TEXT("the title screen has its quit button")), Screen->GetQuitButton()))
		{
			return false;
		}
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke title screen %s name='%s' start='%s' quit='%s' visible=%d"), When, *Name->GetText().ToString(), *Screen->GetStartButton()->GetLabel().ToString(),
			*Screen->GetQuitButton()->GetLabel().ToString(), Screen->IsVisible() ? 1 : 0);
		Test.TestTrue(What(TEXT("the title screen is in the viewport")), Screen->IsVisible() && Screen->GetCachedWidget().IsValid());
		const bool bName = Test.TestEqual(What(TEXT("the name is the data asset's")), Name->GetText().ToString(), Settings->GameName.ToString())
			& Test.TestEqual(What(TEXT("the name")), Name->GetText().ToString(), GameName);
		const bool bStart = Test.TestEqual(What(TEXT("the start label is the data asset's")), Screen->GetStartButton()->GetLabel().ToString(), Settings->StartLabel.ToString())
			& Test.TestEqual(What(TEXT("the start label")), Screen->GetStartButton()->GetLabel().ToString(), StartLabel);
		const bool bQuit = Test.TestEqual(What(TEXT("the quit label is the data asset's")), Screen->GetQuitButton()->GetLabel().ToString(), Settings->QuitLabel.ToString())
			& Test.TestEqual(What(TEXT("the quit label")), Screen->GetQuitButton()->GetLabel().ToString(), QuitLabel);
		return bName && bStart && bQuit;
	}
}

bool FBFSmokeOneRunTest::RunTest(const FString& Parameters)
{
	using namespace BFSmokeTestData;

	TSharedRef<FRun> Run = MakeShared<FRun>();
	Run->StartedAt = FPlatformTime::Seconds();
	IConsoleVariable* SkipHeadlessDrawing = IConsoleManager::Get().FindConsoleVariable(SkipHeadlessDrawingVariable);
	if (!TestNotNull(TEXT("Slate has the headless drawing switch"), SkipHeadlessDrawing))
	{
		return false;
	}
	const int32 SkipHeadlessDrawingBefore = SkipHeadlessDrawing->GetInt();
	SkipHeadlessDrawing->Set(0, ECVF_SetByCode);
	UE_LOG(LogBossFight, Log, TEXT("BFSmoke begin map=%s skip_headless_drawing=%d->0"), TitleMap, SkipHeadlessDrawingBefore);

	// Loads the map in the editor and starts PIE; the queued commands wait until the match has started.
	if (!TestTrue(TEXT("The Title map opens"), AutomationOpenMap(TitleMap)))
	{
		SkipHeadlessDrawing->Set(SkipHeadlessDrawingBefore, ECVF_SetByCode);
		return false;
	}

	// Q-006 AC1: the game starts on the Title map: no player character, no game HUD, the title screen on the menu layer with the focus on
	// its start button.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the Title map has started"), TravelTimeout, []() { return FindStartedPIEWorld(TitleMap) != nullptr; }));
	AddStep(Run, [this, Run]() { return BFSmokeTestTitle::CheckTitle(*this, *Run, TEXT("At the start")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the title screen takes the input and focuses its start button"), StateTimeout, [Run]()
	{
		return BFSmokeTestTitle::IsTitleScreenReady(*Run);
	}));
	// Q-006 AC2: the start button, pressed with an Accept key (Enter), opens the Arena map.
	AddStep(Run, [this, Run]()
	{
		const bool bTexts = BFSmokeTestTitle::CheckTitleScreenShowsSettings(*this, *Run, TEXT("At the start"));
		APlayerController* Controller = FindController(*Run);
		if (!bTexts || !TestNotNull(TEXT("The title has a player controller to press start"), Controller))
		{
			return false;
		}
		PressKey(*Controller, EKeys::Enter);
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the start button opens the Arena map with the player character"), TravelTimeout, []()
	{
		const UWorld* World = FindStartedPIEWorld(ArenaMap);
		return World && Cast<ABFPlayerCharacter>(World->GetFirstPlayerController()->GetPawn()) != nullptr;
	}));

	// AC1: the real map, its game mode, the player character under the player controller, one dragon.
	AddStep(Run, [this, Run]()
	{
		UWorld* World = FindPIEWorld();
		if (!TestNotNull(TEXT("A PIE world runs"), World))
		{
			return false;
		}
		Run->World = World;
		TestEqual(TEXT("The PIE world is the Arena map"), MapOf(*World), FString(ArenaMap));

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
		TestTrue(TEXT("The PIE viewport client is CommonUI's, so the menus can block game input"), World->GetGameViewport() && World->GetGameViewport()->IsA<UCommonGameViewportClient>());
		const ABFHUD* HUD = Cast<ABFHUD>(Controller->GetHUD());
		if (!TestNotNull(TEXT("The Arena map has the game HUD"), HUD) || !FocusViewportAndReactivateLayer(*this, *World, HUD->GetMenuLayer()))
		{
			return false;
		}
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke started world=%s game_mode=%s player=%s player_start=%s dragon=%s dragon_location=%s dragon_states=%s"),
			*World->GetName(), *GetNameSafe(GameMode ? GameMode->GetClass() : nullptr), *Player->GetName(), *Run->PlayerStartLocation.ToCompactString(),
			*Bosses[0]->GetName(), *Run->DragonStartLocation.ToCompactString(), *DragonStates(*Run));
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the dragon sleeps in Dormant at the start"), StateTimeout, [Run]() { return IsDragonIn(*Run, DormantState); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the menu layer gives the input to the game"), StateTimeout, [Run]() { return InputModeName(*Run) == TEXT("Game"); }));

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

	// Q-005 AC1: the death banner comes on screen, then leaves it on its own before the retry stands the player up.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the death banner is on screen"), StateTimeout, [Run]()
	{
		return IsBannerOnScreen(*Run) && BannerText(*Run) == DeathText && RetryCount(*Run) == 0;
	}));
	AddStep(Run, [this, Run]() { return CheckBannerShowsSettings(*this, *Run, false); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the death banner leaves the screen"), RetryTimeout, [Run]()
	{
		if (IsBannerOnScreen(*Run) && RetryCount(*Run) == 0)
		{
			return false;
		}
		const ABFHUD* HUD = FindHUD(*Run);
		Run->RetriesWhenDeathBannerEnded = RetryCount(*Run);
		Run->bDeathBannerEndedOnItsOwn = HUD && HUD->GetResultBanner() && HUD->GetResultBanner()->IsFinished();
		return true;
	}));
	AddStep(Run, [this, Run]()
	{
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke death banner ended retries=%d on_its_own=%d death_to_end=%.2f"), Run->RetriesWhenDeathBannerEnded,
			Run->bDeathBannerEndedOnItsOwn ? 1 : 0, FPlatformTime::Seconds() - Run->KilledAt);
		const bool bBeforeRetry = TestEqual(TEXT("The death banner leaves the screen before the retry"), Run->RetriesWhenDeathBannerEnded, 0);
		const bool bOnItsOwn = TestTrue(TEXT("The death banner ran to its end (it was not cut off)"), Run->bDeathBannerEndedOnItsOwn);
		return bBeforeRetry && bOnItsOwn;
	});

	// AC2: the death sequence plays out and the retry starts once.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the retry starts"), RetryTimeout, [Run]()
	{
		const UWorld* World = Run->World.Get();
		const UBFFightFlowSubsystem* Flow = World ? World->GetSubsystem<UBFFightFlowSubsystem>() : nullptr;
		return Flow && Flow->GetRetryCount() > 0;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the dragon sleeps in Dormant after the retry"), StateTimeout, [Run]() { return IsDragonIn(*Run, DormantState); }));
	AddStep(Run, [this, Run]() { return CheckRunReset(*this, *Run, 1); });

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
	// The victory stretch runs with every key let go: the guard pressed again above is let go, and the lock-on target is gone.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("two frames after letting go of the keys again"), BFSmokeTestLeftover::WaitTimeout, [Leftover]()
	{
		return GFrameCounter >= Leftover->ReleasedFrame + 2;
	}));
	AddStep(Run, [this, Run, Leftover]()
	{
		const ABFPlayerCharacter* Player = Run->Player.Get();
		if (!TestNotNull(TEXT("The player is there before the victory stretch"), Player))
		{
			return false;
		}
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke before victory %s"), *BFSmokeTestLeftover::Describe(*Player, *Leftover));
		const bool bGuard = TestFalse(TEXT("Before the victory stretch: the guard key is let go"), BFSmokeTestLeftover::IsHeld(*Player, Leftover->GuardAction));
		const bool bDodge = TestFalse(TEXT("Before the victory stretch: the dodge key is let go"), BFSmokeTestLeftover::IsHeld(*Player, Leftover->DodgeAction));
		const bool bMove = TestFalse(TEXT("Before the victory stretch: the stick is let go"), BFSmokeTestLeftover::IsHeld(*Player, Leftover->MoveAction));
		const bool bTarget = TestFalse(TEXT("Before the victory stretch: the lock-on target is gone"), IsValid(Leftover->LockOnTarget.Get()));
		return bGuard && bDodge && bMove && bTarget;
	});


	// Q-005 AC2: the run moves off its start again and the dragon dies. The victory banner comes on screen and leaves it, then the result menu
	// opens on the menu layer and takes the input. The player locks on to a test target first, so the retry from the menu, which respawns a
	// living player, has a lock-on to clear.
	TSharedRef<BFSmokeTestLeftover::FState> VictoryLockOn = MakeShared<BFSmokeTestLeftover::FState>();
	AddStep(Run, [this, Run, VictoryLockOn]()
	{
		ABFPlayerCharacter* Player = Run->Player.Get();
		ABFBossCharacter* Dragon = Run->Dragon.Get();
		if (!TestNotNull(TEXT("The player is still there before the victory"), Player) || !TestNotNull(TEXT("The dragon is still there before the victory"), Dragon))
		{
			return false;
		}
		UAbilitySystemComponent* PlayerASC = Player->GetAbilitySystemComponent();
		UAbilitySystemComponent* DragonASC = Dragon->GetAbilitySystemComponent();
		Player->TeleportTo(Run->PlayerStartLocation + PlayerDisplacement, Player->GetActorRotation(), false, true);
		PlayerASC->SetNumericAttributeBase(UBFPlayerAttributeSet::GetFlaskChargesAttribute(), 0.f);
		SetHP(*PlayerASC, MaxHP(*PlayerASC) * 0.5f);
		Dragon->SetActorLocation(Run->DragonStartLocation + DragonDisplacement, false, nullptr, ETeleportType::TeleportPhysics);
		TestFalse(TEXT("The banner is off screen before the victory"), IsBannerOnScreen(*Run));
		TestEqual(TEXT("No menu is open before the victory"), MenuCount(*Run), 0);

		// The same spot as the Q-012 target: ahead of the player, toward the dragon, in lock-on reach.
		const FVector Spot = Run->PlayerStartLocation + PlayerDisplacement;
		const FVector Ahead = (Run->DragonStartLocation - Run->PlayerStartLocation).GetSafeNormal2D();
		VictoryLockOn->LockOnTarget = ABFTestLockOnTarget::SpawnTestTarget(Run->World.Get(), nullptr,
			FTransform(Spot + Ahead * BFSmokeTestLeftover::TargetAhead + FVector(0.f, 0.f, BFSmokeTestLeftover::TargetHeight)), { NAME_None });
		const FRotator Facing(0.f, Ahead.Rotation().Yaw, 0.f);
		Player->TeleportTo(Spot, Facing, false, true);
		Player->GetController()->SetControlRotation(Facing);
		return TestNotNull(TEXT("The victory lock-on target spawns"), VictoryLockOn->LockOnTarget.Get());
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the player locks on before the victory"), BFSmokeTestLeftover::LockOnTimeout, [Run, VictoryLockOn]()
	{
		return BFSmokeTestLeftover::TryLockOn(*Run, *VictoryLockOn);
	}));
	AddStep(Run, [this, Run]()
	{
		ABFPlayerCharacter* Player = Run->Player.Get();
		ABFBossCharacter* Dragon = Run->Dragon.Get();
		if (!TestNotNull(TEXT("The player is still there for the killing blow"), Player) || !TestNotNull(TEXT("The dragon is still there for the killing blow"), Dragon))
		{
			return false;
		}
		const UAbilitySystemComponent* PlayerASC = Player->GetAbilitySystemComponent();
		UAbilitySystemComponent* DragonASC = Dragon->GetAbilitySystemComponent();
		TestTrue(TEXT("The player is locked on at the killing blow"), PlayerASC->HasMatchingGameplayTag(BFGameplayTags::State_LockOn));
		Run->DragonKilledAt = FPlatformTime::Seconds();
		SetHP(*DragonASC, 0.f);
		const UBFFightFlowSubsystem* Flow = FindFlow(*Run);
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke dragon killed hp=%.2f defeated=%d player_moved=%.1f input=%s"), HP(*DragonASC), Flow && Flow->IsBossDefeated() ? 1 : 0,
			FVector::Dist(Player->GetActorLocation(), Run->PlayerStartLocation), *InputModeName(*Run));
		const bool bDead = TestEqual(TEXT("The dragon's HP after the killing blow"), HP(*DragonASC), 0.f);
		const bool bDefeated = TestTrue(TEXT("The fight flow knows the boss is defeated"), Flow && Flow->IsBossDefeated());
		return bDead && bDefeated;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the victory banner is on screen"), StateTimeout, [Run]()
	{
		return IsBannerOnScreen(*Run) && BannerText(*Run) == VictoryText;
	}));
	AddStep(Run, [this, Run]() { return CheckBannerShowsSettings(*this, *Run, true); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the victory banner leaves the screen"), StateTimeout, [Run]()
	{
		if (IsBannerOnScreen(*Run))
		{
			return false;
		}
		Run->MenusWhenVictoryBannerEnded = MenuCount(*Run);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the result menu opens"), StateTimeout, [Run]()
	{
		const UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		return Menu && Menu->IsActivated();
	}));
	// The action router applies the menu's input config and focus on its own tick after the push.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the result menu takes the input and focuses its retry button"), StateTimeout, [Run]()
	{
		UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		UBFTextButton* RetryButton = Menu ? Menu->GetRetryButton() : nullptr;
		APlayerController* Controller = FindController(*Run);
		return RetryButton && InputModeName(*Run) == TEXT("Menu") && (RetryButton->HasUserFocus(Controller) || RetryButton->HasUserFocusedDescendants(Controller));
	}));
	// Presses the menu's retry button the way a player does: an Accept key (Enter) to the button that has the keyboard focus.
	AddStep(Run, [this, Run]()
	{
		TestEqual(TEXT("No menu is open while the victory banner is on screen"), Run->MenusWhenVictoryBannerEnded, 0);
		UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		UBFTextButton* RetryButton = Menu ? Menu->GetRetryButton() : nullptr;
		if (!TestNotNull(TEXT("The result menu has its retry button"), RetryButton))
		{
			return false;
		}
		TestEqual(TEXT("Menus open on the menu layer"), MenuCount(*Run), 1);
		TestTrue(TEXT("The result menu is in the viewport"), Menu->IsVisible() && Menu->GetCachedWidget().IsValid());
		TestEqual(TEXT("The retry button's label"), RetryButton->GetLabel().ToString(), FString(TEXT("다시 싸우기")));
		const UCommonUIActionRouterBase* Router = FindRouter(*Run);
		if (!TestNotNull(TEXT("The player has the CommonUI action router"), Router))
		{
			return false;
		}
		TestEqual(TEXT("The input goes to the menu"), InputModeName(*Run), FString(TEXT("Menu")));
		TestFalse(TEXT("The game takes no input while the menu is open"), Router->CanProcessNormalGameInput());
		APlayerController* Controller = FindController(*Run);
		const ULocalPlayer* LocalPlayer = Controller ? Controller->GetLocalPlayer() : nullptr;
		const TSharedPtr<SWidget> Focused = LocalPlayer ? FSlateApplication::Get().GetUserFocusedWidget(LocalPlayer->GetSlateUser()->GetUserIndex()) : nullptr;
		const bool bButtonFocused = RetryButton->HasUserFocusedDescendants(Controller) || RetryButton->HasUserFocus(Controller);
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke result menu open menu=%s input=%s focused=%s button_focused=%d"), *Menu->GetName(), *InputModeName(*Run),
			Focused ? *Focused->GetTypeAsString() : TEXT("(none)"), bButtonFocused ? 1 : 0);
		if (!TestTrue(TEXT("The retry button has the keyboard focus"), bButtonFocused))
		{
			return false;
		}
		const ABFPlayerCharacter* Player = Run->Player.Get();
		if (!TestTrue(TEXT("The player still holds the lock-on when the retry is chosen"), Player && Player->GetLockOn()->IsLockedOn()))
		{
			return false;
		}
		const uint32 SlateUser = LocalPlayer->GetSlateUser()->GetUserIndex();
		const FKeyEvent Accept(EKeys::Enter, FModifierKeysState(), SlateUser, false, 0, 0);
		FSlateApplication::Get().ProcessKeyDownEvent(Accept);
		FSlateApplication::Get().ProcessKeyUpEvent(Accept);
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the retry from the result menu starts"), RetryTimeout, [Run]() { return RetryCount(*Run) == 2; }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the dragon sleeps in Dormant after the retry from the menu"), StateTimeout, [Run]() { return IsDragonIn(*Run, DormantState); }));
	// The stack lets the closed menu go once its deactivation has run, a frame after the retry.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the result menu leaves the menu layer"), StateTimeout, [Run]() { return MenuCount(*Run) == 0; }));
	// Q-005 AC3: the same reset as the retry after a death, the menu is closed, the input is back with the game, and the map was not opened again.
	AddStep(Run, [this, Run]()
	{
		const bool bReset = CheckRunReset(*this, *Run, 2);
		const UCommonUIActionRouterBase* Router = FindRouter(*Run);
		TestEqual(TEXT("No menu is open after the retry"), MenuCount(*Run), 0);
		TestFalse(TEXT("The banner is off screen after the retry"), IsBannerOnScreen(*Run));
		TestEqual(TEXT("The input is back with the game"), InputModeName(*Run), FString(TEXT("Game")));
		TestTrue(TEXT("The game takes input again"), Router && Router->CanProcessNormalGameInput());
		const UBFFightFlowSubsystem* Flow = FindFlow(*Run);
		TestFalse(TEXT("The fight flow no longer counts the boss as defeated"), Flow && Flow->IsBossDefeated());
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke after menu retry retries=%d menus=%d input=%s kill_to_check=%.2f"), RetryCount(*Run), MenuCount(*Run), *InputModeName(*Run),
			FPlatformTime::Seconds() - Run->DragonKilledAt);
		return bReset;
	});
	// The retry from the menu lets go of the lock-on the living player held through the victory.
	AddStep(Run, [this, Run, VictoryLockOn]()
	{
		const ABFPlayerCharacter* Player = Run->Player.Get();
		if (!TestNotNull(TEXT("The player is there after the retry from the menu"), Player))
		{
			return false;
		}
		const bool bTag = TestFalse(TEXT("After the retry from the menu: no State.LockOn"), Player->GetAbilitySystemComponent()->HasMatchingGameplayTag(BFGameplayTags::State_LockOn));
		const bool bLock = TestFalse(TEXT("After the retry from the menu: the lock-on is released"), Player->GetLockOn()->IsLockedOn());
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke after menu retry lock_on=%s"), Player->GetLockOn()->IsLockedOn() ? *GetNameSafe(Player->GetLockOn()->GetTarget()) : TEXT("none"));
		if (AActor* Target = VictoryLockOn->LockOnTarget.Get())
		{
			Target->Destroy();
		}
		return bTag && bLock;
	});

	// Q-006 AC2: the dragon dies again, and the result menu's title button, reached with the arrow key and pressed with Enter, opens the
	// Title map.
	AddStep(Run, [this, Run]()
	{
		ABFPlayerCharacter* Player = Run->Player.Get();
		ABFBossCharacter* Dragon = Run->Dragon.Get();
		if (!TestNotNull(TEXT("The player is there for the second victory"), Player) || !TestNotNull(TEXT("The dragon is there for the second victory"), Dragon))
		{
			return false;
		}
		TestFalse(TEXT("The banner is off screen before the second victory"), IsBannerOnScreen(*Run));
		TestEqual(TEXT("No menu is open before the second victory"), MenuCount(*Run), 0);
		Run->DragonKilledAt = FPlatformTime::Seconds();
		SetHP(*Dragon->GetAbilitySystemComponent(), 0.f);
		const UBFFightFlowSubsystem* Flow = FindFlow(*Run);
		return TestTrue(TEXT("The fight flow knows the boss is defeated again"), Flow && Flow->IsBossDefeated());
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the second victory banner is on screen"), StateTimeout, [Run]()
	{
		return IsBannerOnScreen(*Run) && BannerText(*Run) == VictoryText;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the second victory banner leaves the screen"), StateTimeout, [Run]() { return !IsBannerOnScreen(*Run); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the result menu opens again and focuses its retry button"), StateTimeout, [Run]()
	{
		const UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		return Menu && Menu->IsActivated() && InputModeName(*Run) == TEXT("Menu") && HasFocus(Menu->GetRetryButton(), FindController(*Run));
	}));
	AddStep(Run, [this, Run]()
	{
		const UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		const ABFHUD* HUD = FindHUD(*Run);
		const UBFResultSettings* Settings = HUD ? HUD->ResultSettings.Get() : nullptr;
		UBFTextButton* TitleButton = Menu ? Menu->GetTitleButton() : nullptr;
		APlayerController* Controller = FindController(*Run);
		if (!TestNotNull(TEXT("The result menu has its title button"), TitleButton) || !TestNotNull(TEXT("The HUD has the result settings"), Settings)
			|| !TestNotNull(TEXT("The fight has a player controller to choose the title"), Controller))
		{
			return false;
		}
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke result menu again title_label='%s' title_map=%s"), *TitleButton->GetLabel().ToString(), *Settings->TitleMap.ToString());
		TestEqual(TEXT("The title button's label is the data asset's"), TitleButton->GetLabel().ToString(), Settings->TitleLabel.ToString());
		TestEqual(TEXT("The title button's label"), TitleButton->GetLabel().ToString(), TitleLabel);
		TestEqual(TEXT("The title button opens the Title map"), Settings->TitleMap.ToSoftObjectPath().GetLongPackageName(), FString(TitleMap));
		PressKey(*Controller, EKeys::Right);
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the right arrow moves the focus to the title button"), StateTimeout, [Run]()
	{
		const UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		return Menu && HasFocus(Menu->GetTitleButton(), FindController(*Run));
	}));
	AddStep(Run, [this, Run]()
	{
		APlayerController* Controller = FindController(*Run);
		if (!TestNotNull(TEXT("The fight has a player controller to press the title button"), Controller))
		{
			return false;
		}
		PressKey(*Controller, EKeys::Enter);
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the title button opens the Title map"), TravelTimeout, []() { return FindStartedPIEWorld(TitleMap) != nullptr; }));
	AddStep(Run, [this, Run]() { return BFSmokeTestTitle::CheckTitle(*this, *Run, TEXT("Back at the title")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the title screen takes the input and focuses its start button again"), StateTimeout, [Run]()
	{
		return BFSmokeTestTitle::IsTitleScreenReady(*Run);
	}));

	// Q-006 AC3: the quit button, reached with the arrow key and pressed with Enter, asks to quit. The test takes the request in place of
	// the HUD, whose quit is the engine's quit command and would end PIE in the middle of the run, so the run checks the request and not
	// the quit itself.
	AddStep(Run, [this, Run]()
	{
		const bool bTexts = BFSmokeTestTitle::CheckTitleScreenShowsSettings(*this, *Run, TEXT("Back at the title"));
		ABFTitleHUD* TitleHUD = BFSmokeTestTitle::FindTitleHUD(*Run);
		UBFTitleScreenViewModel* TitleScreen = TitleHUD ? TitleHUD->GetTitleScreen() : nullptr;
		APlayerController* Controller = FindController(*Run);
		if (!bTexts || !TestNotNull(TEXT("The title HUD has the title screen view model"), TitleScreen) || !TestNotNull(TEXT("The title has a player controller"), Controller))
		{
			return false;
		}
		TestTrue(TEXT("The title HUD listens for the quit request"), TitleScreen->OnQuitRequested.IsBoundToObject(TitleHUD));
		TitleScreen->OnQuitRequested.RemoveAll(TitleHUD);
		TitleScreen->OnQuitRequested.AddLambda([Run]()
		{
			++Run->QuitRequests;
			Run->QuitRequestedAt = Run->World.IsValid() ? Run->World->GetTimeSeconds() : 0.0;
			UE_LOG(LogBossFight, Log, TEXT("BFSmoke quit requested count=%d"), Run->QuitRequests);
		});
		PressKey(*Controller, EKeys::Down);
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the down arrow moves the focus to the quit button"), StateTimeout, [Run]()
	{
		const UBFTitleScreenWidget* Screen = BFSmokeTestTitle::FindTitleScreen(*Run);
		return Screen && HasFocus(Screen->GetQuitButton(), FindController(*Run));
	}));
	AddStep(Run, [this, Run]()
	{
		APlayerController* Controller = FindController(*Run);
		if (!TestNotNull(TEXT("The title has a player controller to press quit"), Controller))
		{
			return false;
		}
		TestEqual(TEXT("No quit request before the quit button is pressed"), Run->QuitRequests, 0);
		PressKey(*Controller, EKeys::Enter);
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the quit button asks to quit"), StateTimeout, [Run]() { return Run->QuitRequests > 0; }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the title stays up a moment after the quit request"), StateTimeout, [Run]()
	{
		return Run->World.IsValid() && Run->World->GetTimeSeconds() - Run->QuitRequestedAt >= StillUpAfterQuitSeconds;
	}));
	AddStep(Run, [this, Run]()
	{
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke after quit request requests=%d world=%s"), Run->QuitRequests, *GetNameSafe(FindPIEWorld()));
		const bool bOnce = TestEqual(TEXT("The quit button asked to quit once"), Run->QuitRequests, 1);
		const bool bStill = TestTrue(TEXT("PIE still runs the Title map after the request"), FindStartedPIEWorld(TitleMap) == Run->World.Get());
		return bOnce && bStill;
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
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Run, SkipHeadlessDrawingBefore]()
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(SkipHeadlessDrawingVariable))
		{
			Variable->Set(SkipHeadlessDrawingBefore, ECVF_SetByCode);
		}
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke end failed=%d seconds=%.2f"), Run->bFailed || HasAnyErrors() ? 1 : 0, FPlatformTime::Seconds() - Run->StartedAt);
		return true;
	}));
	return true;
}

#endif
