#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFDeathAbility.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "ActiveSound.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "AnimNotifies/AnimNotify_PlayMontageNotify.h"
#include "AudioDevice.h"
#include "AudioThread.h"
#include "Audio/BFMusicComponent.h"
#include "Audio/BFMusicSettings.h"
#include "BossFight.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossCombatSettings.h"
#include "Boss/BFFireResolutionSubsystem.h"
#include "Boss/BFFloorMarkSubsystem.h"
#include "Camera/BFCameraRequestComponent.h"
#include "Camera/CameraShakeBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFDamageReactionSettings.h"
#include "Character/BFDeathRules.h"
#include "Character/BFPlayerCharacter.h"
#include "Character/BFPlayerMovementSettings.h"
#include "Combat/BFLockOnComponent.h"
#include "Combat/BFLockOnSettings.h"
#include "Components/AudioComponent.h"
#include "Components/StateTreeAIComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/WidgetPath.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "GameplayEffect.h"
#include "HAL/IConsoleManager.h"
#include "Widgets/SViewport.h"
#include "HAL/PlatformTime.h"
#include "Containers/Ticker.h"
#include "Player/BFPlayerController.h"
#include "CommonGameViewportClient.h"
#include "CommonInputSubsystem.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Input/BFInputConfig.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Player/BFFightFlowSubsystem.h"
#include "Player/BFGameMode.h"
#include "Player/BFIntroSubsystem.h"
#include "Tests/AutomationCommon.h"
#include "Sound/SoundBase.h"
#include "Tests/BFTestArenaBoundary.h"
#include "Tests/BFTestDissolve.h"
#include "Tests/BFTestLockOnTarget.h"
#include "Tests/BFTestPIE.h"
#include "UI/BFBossHealthBarViewModel.h"
#include "UI/BFHUD.h"
#include "UI/BFIntroSkipWidget.h"
#include "UI/BFKeyGlyphWidget.h"
#include "UI/BFControlsGuideRowWidget.h"
#include "UI/BFControlsGuideRules.h"
#include "UI/BFControlsGuideWidget.h"
#include "UI/BFMenuLayer.h"
#include "UI/BFMenuScreenWidget.h"
#include "UI/BFMenuSoundSettings.h"
#include "UI/BFBlackCoverWidget.h"
#include "UI/BFPauseMenuSettings.h"
#include "UI/BFPauseMenuWidget.h"
#include "UI/BFResultBannerViewModel.h"
#include "UI/BFResultMenuViewModel.h"
#include "UI/BFResultMenuWidget.h"
#include "UI/BFResultBannerRules.h"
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
// (the pause menu and its controls guide, deaths and victories with their banners, sounds and result menu, the retry and the restart),
// the title again, and once more into the fight for the boss intro. Most results are cut short by a copy of the result settings.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSmokeOneRunTest, "BossFight.Smoke.OneRun", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace BFSmokeTestData
{
	const TCHAR* const ArenaMap = TEXT("/Game/_BossFight/Maps/Arena");
	const TCHAR* const TitleMap = TEXT("/Game/_BossFight/Maps/Title/Title");
	const TCHAR* const ResultSettingsPath = TEXT("/Game/_BossFight/UI/Result/DA_ResultScreen.DA_ResultScreen");
	const TCHAR* const TitleGameModeClassName = TEXT("BP_TitleGameMode_C");
	const TCHAR* const PlayerHUDWidgetClassName = TEXT("WBP_PlayerHUD_C");
	const TCHAR* const GameModeClassName = TEXT("BP_GameMode_C");
	const FName DormantState = TEXT("Dormant");
	const FName AwakenState = TEXT("Awaken");
	constexpr float LocationTolerance = 50.f;
	// Moves the player and the dragon off their starts before the death, so a retry that leaves either where it was fails.
	const FVector PlayerDisplacement(0.f, 600.f, 0.f);
	const FVector DragonDisplacement(0.f, 300.f, 0.f);
	// Wall-clock limits, well above the death sequence and the result menu, so only a stuck run times out.
	constexpr float StateTimeout = 10.f;
	constexpr float DeathTimeout = 5.f;
	// The victory banner waits for the dragon's fall (Q-029), far longer than the death banner.
	constexpr float VictoryBannerTimeout = 30.f;
	constexpr float RetryTimeout = 20.f;
	constexpr float EndPlayTimeout = 20.f;
	constexpr float BannerTimeDilation = 4.f;
	constexpr float TravelTimeout = 60.f;
	// The longest start of a sound measured without a load is 0.035 s.
	constexpr double MinSoundToMapLoadSeconds = 0.05;
	const FName BandWidgetName(TEXT("SizeBox_Band"));
	const FName BannerTextWidgetName(TEXT("TextBlock_Result"));
	// -nullrhi skips painting and ticking widgets. The menu stack lets a closed menu go from a widget tick, so without painting the result
	// menu never leaves the menu layer (2026-12-19, smoke run with the switch left on). The test paints widgets as a rendered game does.
	const TCHAR* const SkipHeadlessDrawingVariable = TEXT("Slate.SkipWidgetDrawingInHeadlessMode");

	// Where the run's cursor is. Slate makes up cursor moves of its own after any input and reads the PC's mouse for them, so without a
	// cursor of the test's own the hover depends on where the PC's mouse lies (Q-022).
	TOptional<FVector2D> TestCursorPosition;

	// CommonUI puts the PC's cursor back when the input switches to the mouse and keyboard, so each input of the test ends with this.
	void PinCursor()
	{
		if (!TestCursorPosition)
		{
			return;
		}
		FSlateApplication& Slate = FSlateApplication::Get();
		const TSharedPtr<FSlateUser> User = Slate.GetCursorUser();
		if (Slate.IsUsingPlatformCursorForCursorUser())
		{
			Slate.UsePlatformCursorForCursorUser(false);
			User->SetCursorPosition(*TestCursorPosition);
		}
		else
		{
			TestCursorPosition = FVector2D(User->GetCursorPosition());
		}
	}

	void ReleaseCursor(FDelegateHandle PinHandle)
	{
		TestCursorPosition.Reset();
		FSlateApplication::Get().OnPreTick().Remove(PinHandle);
		FSlateApplication::Get().UsePlatformCursorForCursorUser(true);
	}

	// What the audio device plays, looked at once a frame on the audio thread (Q-024).
	struct FHeardSounds
	{
		FCriticalSection Lock;
		TSet<FName> Now;
		TMap<FName, double> LastHeardAt;
		// The start of the frame that last heard the sound plus the length of the frame before it: how far the device's fade reaches in that frame.
		TMap<FName, double> FadeReach;
	};

	// What the run saw while a banner showed, for the result menu that opens after it.
	struct FBannerWatch
	{
		// How often the run found the banner on screen. Long frames can step over a short one.
		int32 Looks = 0;
		uint64 LastLookFrame = 0;
		int32 Menus = 0;
		// From the frame that ended the banner: how late the menu after it may open.
		float LongestFrameSeconds = 0.f;
	};

	// How a dead body dissolved, looked at once a frame from the death on. The times are world seconds.
	struct FDissolveWatch
	{
		double DiedAt = -1.0;
		double DissolvedAt = -1.0;
		// Of the frames from the death to the end of the dissolve.
		float LongestFrameSeconds = 0.f;
	};

	struct FRun
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ABFPlayerCharacter> Player;
		TWeakObjectPtr<ABFBossCharacter> Dragon;
		FVector PlayerStartLocation = FVector::ZeroVector;
		FVector DragonStartLocation = FVector::ZeroVector;
		// The last retry as it ended its call, before any frame moved the player on.
		int32 RetrySeen = 0;
		float PlayerOffsetAtRetry = -1.f;
		double RetryWorldSeconds = 0.0;
		double StartedAt = 0.0;
		double KilledAt = 0.0;
		double DragonKilledAt = 0.0;
		// World time of a killing blow, which stands still under a pause.
		double VictoryStartWorldSeconds = 0.0;
		// What the run saw when a banner left the screen.
		int32 RetriesWhenDeathBannerEnded = -1;
		bool bDeathBannerEndedOnItsOwn = false;
		FBannerWatch BannerWatch;
		FDissolveWatch DissolveWatch;
		// The result menu's blackout when the menu was first seen active, and its black image, to see it gone after the retry.
		float BlackoutWhenMenuOpened = -1.f;
		TWeakObjectPtr<UImage> ResultBlackout;
		// The sounds the menus played since the last look, in order (Q-023).
		TArray<FString> MenuSounds;
		double LastMenuSoundAt = 0.0;
		// For each map the menus opened, the seconds between the last sound and the start of the load.
		TArray<double> SoundToMapLoadSeconds;
		// The menu HUD's cover was black in the last drawn frame, and what that was at the start of each of those loads (Q-104).
		bool bBlackDrawn = false;
		TArray<bool> BlackAtMapLoad;
		// The opening cover when the title was chosen under it, and the least it had until the load.
		TOptional<float> OpeningWhenLeaving;
		float LeastOpeningWhileLeaving = 1.f;
		// What the banners' sounds did since the last look, in order, with the map loads between them (Q-024).
		TArray<FString> ResultSounds;
		double ResultSoundFadingAt = 0.0;
		// The start of the frame before the one the fade starts in.
		double ResultSoundFadingFrom = 0.0;
		TSharedRef<FHeardSounds, ESPMode::ThreadSafe> Heard = MakeShared<FHeardSounds, ESPMode::ThreadSafe>();
		int32 QuitRequests = 0;
		uint64 QuitRequestFrame = 0;
		bool bFailed = false;
	};

	using BFTestPIE::FindPIEWorld;
	using BFTestPIE::RequestClosePIEWindow;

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
		PinCursor();
	}

	bool HasFocus(const UWidget* Widget, APlayerController* Controller)
	{
		return Widget && Controller && (Widget->HasUserFocus(Controller) || Widget->HasUserFocusedDescendants(Controller));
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

	const UBFResultSettings& ResultSettingsAsset()
	{
		return *LoadObject<UBFResultSettings>(nullptr, ResultSettingsPath);
	}

	bool IsDeathBannerOnScreen(const FRun& Run)
	{
		return IsBannerOnScreen(Run) && BannerText(Run) == ResultSettingsAsset().DeathBanner.Text.ToString();
	}

	bool IsVictoryBannerOnScreen(const FRun& Run)
	{
		return IsBannerOnScreen(Run) && BannerText(Run) == ResultSettingsAsset().VictoryBanner.Text.ToString();
	}

	// Gives the HUD a copy of the result settings with short banners, so a result does not take its whole time. The death banner keeps its
	// delay: the victory sound has to be gone when it comes. The next map's HUD has the data asset again.
	UBFResultSettings* ShortenResults(FAutomationTestBase& Test, const FRun& Run)
	{
		ABFHUD* HUD = FindHUD(Run);
		if (!Test.TestNotNull(TEXT("The HUD is there to get short results"), HUD))
		{
			return nullptr;
		}
		UBFResultSettings* Short = DuplicateObject<UBFResultSettings>(&ResultSettingsAsset(), GetTransientPackage());
		for (FBFResultBannerStyle* Banner : { &Short->VictoryBanner, &Short->DeathBanner })
		{
			Banner->DelaySeconds = 0.3f;
			Banner->FadeInSeconds = Banner->FadeOutSeconds = 0.1f;
			Banner->HoldSeconds = 0.6f;
		}
		Short->MenuDelaySeconds = 0.1f;
		Short->BlackoutSeconds = 0.5f;
		HUD->ResultSettings = Short;
		return Short;
	}

	void RestoreResults(const FRun& Run)
	{
		FindHUD(Run)->ResultSettings = &ResultSettingsAsset();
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
		Test.TestFalse(TEXT("The two banners say different things"), Settings->VictoryBanner.Text.EqualTo(Settings->DeathBanner.Text));
		const bool bHeight = Test.TestEqual(Name + TEXT(": the band height is the data asset's"), Band->GetHeightOverride(), ExpectedHeight, 0.01f);
		return bText && bFont && bHeight;
	}

	UBFResultMenuWidget* FindResultMenu(const FRun& Run)
	{
		const ABFHUD* HUD = FindHUD(Run);
		const UBFMenuLayer* Layer = HUD ? HUD->GetMenuLayer() : nullptr;
		return Layer ? Cast<UBFResultMenuWidget>(Layer->GetTopMenu()) : nullptr;
	}

	// Q-021: the result menu takes a choice once its blackout is complete, and its band is whole once the band's fade-in ends.
	bool IsResultPromptShown(const FRun& Run)
	{
		const ABFHUD* HUD = FindHUD(Run);
		const UBFResultMenuViewModel* ViewModel = HUD ? HUD->GetResultMenu() : nullptr;
		return ViewModel && ViewModel->CanChoose() && ViewModel->GetPromptOpacity() >= 1.f;
	}

	// The widget is in a window's widget tree, so it is drawn.
	bool IsInSlateWindow(const UWidget* Widget)
	{
		const TSharedPtr<SWidget> Slate = Widget ? Widget->GetCachedWidget() : nullptr;
		FWidgetPath Path;
		return Slate.IsValid() && FSlateApplication::Get().FindPathToWidget(Slate.ToSharedRef(), Path);
	}

	// Q-021: once the band shows, an opaque black image covers the viewport, the fight HUD is hidden, and the band
	// holds the data asset's prompt over the retry button, left, and the title button, right.
	bool CheckResultMenuScreen(FAutomationTestBase& Test, FRun& Run, const TCHAR* When)
	{
		const auto What = [When](const FString& Text) { return FString::Printf(TEXT("%s: %s"), When, *Text); };
		const ABFHUD* HUD = FindHUD(Run);
		const UBFResultSettings* Settings = HUD ? HUD->ResultSettings.Get() : nullptr;
		const UBFResultMenuWidget* Menu = FindResultMenu(Run);
		UImage* Blackout = Menu ? Menu->GetBlackoutImage() : nullptr;
		const UWidget* Band = Menu ? Menu->GetPromptBand() : nullptr;
		const UTextBlock* Prompt = Menu ? Menu->GetPromptTextBlock() : nullptr;
		const UBFTextButton* Retry = Menu ? Menu->GetRetryButton() : nullptr;
		const UBFTextButton* Title = Menu ? Menu->GetTitleButton() : nullptr;
		const UWorld* World = Run.World.Get();
		const UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
		const TSharedPtr<SViewport> ViewportWidget = Viewport ? Viewport->GetGameViewportWidget() : nullptr;
		if (!Test.TestNotNull(*What(TEXT("the HUD has the result settings")), Settings) || !Test.TestNotNull(*What(TEXT("the result menu has its black image")), Blackout)
			|| !Test.TestNotNull(*What(TEXT("the result menu has its band")), Band) || !Test.TestNotNull(*What(TEXT("the band has its prompt")), Prompt)
			|| !Test.TestNotNull(*What(TEXT("the band has its retry button")), Retry) || !Test.TestNotNull(*What(TEXT("the band has its title button")), Title)
			|| !Test.TestTrue(*What(TEXT("the game viewport widget is there")), ViewportWidget.IsValid()))
		{
			return false;
		}
		Run.ResultBlackout = Blackout;
		const FVector2f BlackoutSize = Blackout->GetCachedGeometry().GetAbsoluteSize();
		const FVector2f ViewportSize = ViewportWidget->GetTickSpaceGeometry().GetAbsoluteSize();
		const UUserWidget* PlayerHUD = HUD->GetPlayerHUDWidget();
		const UPanelWidget* Row = Retry->GetParent();
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke result menu screen %s blackout_opacity=%.3f colour=%s size=%s viewport=%s hud=%s band_opacity=%.3f prompt='%s' row=%s retry=%d title=%d"),
			When, Blackout->GetRenderOpacity(), *Blackout->GetColorAndOpacity().ToString(), *BlackoutSize.ToString(), *ViewportSize.ToString(),
			PlayerHUD ? *UEnum::GetValueAsString(PlayerHUD->GetVisibility()) : TEXT("none"), Band->GetRenderOpacity(), *Prompt->GetText().ToString(), *GetNameSafe(Row),
			Row ? Row->GetChildIndex(Retry) : -1, Row ? Row->GetChildIndex(Title) : -1);
		bool bOk = Test.TestTrue(*What(TEXT("the black image is drawn")), Blackout->IsVisible() && IsInSlateWindow(Blackout));
		bOk &= Test.TestEqual(*What(TEXT("the black image is fully opaque")), Blackout->GetRenderOpacity(), 1.f, 0.001f);
		bOk &= Test.TestTrue(*What(FString::Printf(TEXT("the black image's colour %s is opaque black"), *Blackout->GetColorAndOpacity().ToString())),
			Blackout->GetColorAndOpacity().Equals(FLinearColor::Black, 0.001f));
		bOk &= Test.TestTrue(*What(FString::Printf(TEXT("the black image (%s) covers the viewport (%s)"), *BlackoutSize.ToString(), *ViewportSize.ToString())),
			ViewportSize.X > 0.f && BlackoutSize.Equals(ViewportSize, 1.f));
		bOk &= Test.TestTrue(*What(TEXT("the fight HUD is hidden")), PlayerHUD && !PlayerHUD->IsVisible());
		bOk &= Test.TestTrue(*What(TEXT("the band is drawn")), Band->IsVisible() && IsInSlateWindow(Band));
		bOk &= Test.TestEqual(*What(TEXT("the band is fully shown")), Band->GetRenderOpacity(), 1.f, 0.001f);
		bOk &= Test.TestEqual(*What(TEXT("the prompt is the data asset's")), Prompt->GetText().ToString(), Settings->PromptText.ToString());
		bOk &= Test.TestTrue(*What(TEXT("the two buttons sit in one horizontal row")), Row && Row->IsA<UHorizontalBox>() && Row == Title->GetParent());
		bOk &= Test.TestTrue(*What(TEXT("the retry button comes before the title button")), Row && Row->GetChildIndex(Retry) >= 0 && Row->GetChildIndex(Retry) < Row->GetChildIndex(Title));
		bOk &= Test.TestEqual(*What(TEXT("the retry button's label is the data asset's")), Retry->GetLabel().ToString(), Settings->RetryLabel.ToString());
		bOk &= Test.TestEqual(*What(TEXT("the title button's label is the data asset's")), Title->GetLabel().ToString(), Settings->TitleLabel.ToString());
		bOk &= Test.TestTrue(*What(FString::Printf(TEXT("the blackout started from clear (%.3f when the menu opened)"), Run.BlackoutWhenMenuOpened)),
			Run.BlackoutWhenMenuOpened >= 0.f && Run.BlackoutWhenMenuOpened < 0.5f);
		bOk &= Test.TestTrue(*What(TEXT("the fully shown band takes the pointer")), Band->GetVisibility() == ESlateVisibility::SelfHitTestInvisible);
		bOk &= Test.TestTrue(*What(TEXT("the buttons of the fully shown band take the focus")), Retry->IsFocusable() && Title->IsFocusable());
		return bOk;
	}

	// Q-021 review: what the result menu did with the input it got before its band was fully shown, and the pause race.
	struct FResultMenuEarlyInput
	{
		~FResultMenuEarlyInput() { StopPauseRace(); }

		void StopPauseRace()
		{
			if (PauseRace.IsValid())
			{
				FWorldDelegates::OnWorldPreActorTick.Remove(PauseRace);
				PauseRace.Reset();
			}
		}

		FDelegateHandle PauseRace;
		uint64 PauseRaceFrame = 0;
		bool bPauseRaceOpened = false;
		int32 RetryClicks = 0;
		int32 TitleClicks = 0;
		int32 RetriesBefore = -1;
		bool bButtonsWatched = false;
	};

	// The Q-021 review's race: the pause opens in the frame the result menu opens, after the world read its pause at the start of the
	// frame and before the HUD ticks, as a pause key read by the player controller's tick does. The HUD still ticks in that frame and
	// opens the result menu.
	void StartPauseRace(const TSharedRef<FRun>& Run, const TSharedRef<FResultMenuEarlyInput>& Input)
	{
		const TWeakPtr<FRun> WeakRun = Run;
		const TWeakPtr<FResultMenuEarlyInput> WeakInput = Input;
		Input->PauseRace = FWorldDelegates::OnWorldPreActorTick.AddLambda([WeakRun, WeakInput](UWorld* World, ELevelTick, float DeltaSeconds)
		{
			const TSharedPtr<FRun> PinnedRun = WeakRun.Pin();
			const TSharedPtr<FResultMenuEarlyInput> PinnedInput = WeakInput.Pin();
			if (!PinnedRun || !PinnedInput || PinnedInput->PauseRaceFrame != 0 || World != PinnedRun->World.Get())
			{
				return;
			}
			ABFHUD* HUD = FindHUD(*PinnedRun);
			const UBFResultBannerViewModel* Banner = HUD ? HUD->GetResultBanner() : nullptr;
			const UBFResultSettings* Settings = HUD ? HUD->ResultSettings.Get() : nullptr;
			if (!Banner || !Settings || HUD->GetResultPhase() != EBFResultPhase::Victory
				|| !BFResultBannerRules::ShouldOpenMenu(EBFResultPhase::Victory, Banner->GetTiming(), Settings->MenuDelaySeconds, HUD->GetResultPhaseSeconds() + DeltaSeconds))
			{
				return;
			}
			PinnedInput->PauseRaceFrame = GFrameCounter;
			PinnedInput->bPauseRaceOpened = HUD->TryOpenPauseMenu();
			UE_LOG(LogBossFight, Log, TEXT("BFSmoke pause race frame=%llu opened=%d paused=%d phase_seconds=%.4f delta=%.4f"), PinnedInput->PauseRaceFrame,
				PinnedInput->bPauseRaceOpened ? 1 : 0, World->IsPaused() ? 1 : 0, HUD->GetResultPhaseSeconds(), DeltaSeconds);
		});
	}

	// Counts the clicks of the result menu's buttons, to see that none goes through before the band is fully shown.
	bool WatchResultButtons(FAutomationTestBase& Test, const FRun& Run, const TSharedRef<FResultMenuEarlyInput>& Input)
	{
		UBFResultMenuWidget* Menu = FindResultMenu(Run);
		UBFTextButton* Retry = Menu ? Menu->GetRetryButton() : nullptr;
		UBFTextButton* Title = Menu ? Menu->GetTitleButton() : nullptr;
		if (!Test.TestNotNull(TEXT("The result menu has its retry button to watch"), Retry) || !Test.TestNotNull(TEXT("The result menu has its title button to watch"), Title))
		{
			return false;
		}
		if (!Input->bButtonsWatched)
		{
			const TWeakPtr<FResultMenuEarlyInput> WeakInput = Input;
			Retry->OnClicked().AddLambda([WeakInput]() { if (const TSharedPtr<FResultMenuEarlyInput> Pinned = WeakInput.Pin()) { ++Pinned->RetryClicks; } });
			Title->OnClicked().AddLambda([WeakInput]() { if (const TSharedPtr<FResultMenuEarlyInput> Pinned = WeakInput.Pin()) { ++Pinned->TitleClicks; } });
			Input->bButtonsWatched = true;
		}
		Input->RetryClicks = 0;
		Input->TitleClicks = 0;
		Input->RetriesBefore = RetryCount(Run);
		return true;
	}

	// Q-021 review: until the band is fully shown, the menu takes no choice, the band takes no pointer, and neither button takes the focus.
	bool CheckResultMenuWaits(FAutomationTestBase& Test, const FRun& Run, const TCHAR* When)
	{
		const auto What = [When](const FString& Text) { return FString::Printf(TEXT("%s: %s"), When, *Text); };
		const ABFHUD* HUD = FindHUD(Run);
		const UBFResultMenuViewModel* ViewModel = HUD ? HUD->GetResultMenu() : nullptr;
		const UBFResultMenuWidget* Menu = FindResultMenu(Run);
		const UWidget* Band = Menu ? Menu->GetPromptBand() : nullptr;
		const UBFTextButton* Retry = Menu ? Menu->GetRetryButton() : nullptr;
		const UBFTextButton* Title = Menu ? Menu->GetTitleButton() : nullptr;
		APlayerController* Controller = FindController(Run);
		if (!Test.TestNotNull(*What(TEXT("the result menu's view model is there")), ViewModel) || !Test.TestNotNull(*What(TEXT("the result menu has its band")), Band)
			|| !Test.TestNotNull(*What(TEXT("the band has its retry button")), Retry) || !Test.TestNotNull(*What(TEXT("the band has its title button")), Title))
		{
			return false;
		}
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke result menu waits %s elapsed=%.3f blackout=%.3f band=%.3f visibility=%s focusable=%d/%d focus=%d/%d"), When,
			ViewModel->GetElapsedSeconds(), ViewModel->GetBlackoutOpacity(), ViewModel->GetPromptOpacity(), *UEnum::GetValueAsString(Band->GetVisibility()),
			Retry->IsFocusable() ? 1 : 0, Title->IsFocusable() ? 1 : 0, HasFocus(Retry, Controller) ? 1 : 0, HasFocus(Title, Controller) ? 1 : 0);
		bool bOk = Test.TestTrue(*What(TEXT("the menu takes no choice yet")), ViewModel->IsOpen() && !ViewModel->CanChoose());
		bOk &= Test.TestTrue(*What(TEXT("the band takes no pointer")), Band->GetVisibility() == ESlateVisibility::HitTestInvisible);
		bOk &= Test.TestFalse(*What(TEXT("the buttons take no focus")), Retry->IsFocusable() || Title->IsFocusable());
		bOk &= Test.TestFalse(*What(TEXT("neither button has the focus")), HasFocus(Retry, Controller) || HasFocus(Title, Controller));
		return bOk;
	}

	// Q-021 review: the presses before the band was fully shown chose nothing.
	bool CheckResultMenuIgnoredEarlyInput(FAutomationTestBase& Test, const FRun& Run, const FResultMenuEarlyInput& Input, const TCHAR* When)
	{
		const auto What = [When](const FString& Text) { return FString::Printf(TEXT("%s: %s"), When, *Text); };
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke result menu early input %s retry_clicks=%d title_clicks=%d retries=%d before=%d"), When, Input.RetryClicks, Input.TitleClicks,
			RetryCount(Run), Input.RetriesBefore);
		bool bOk = Test.TestEqual(*What(TEXT("retry button clicks before the band was fully shown")), Input.RetryClicks, 0);
		bOk &= Test.TestEqual(*What(TEXT("title button clicks before the band was fully shown")), Input.TitleClicks, 0);
		bOk &= Test.TestEqual(*What(TEXT("no retry started before the band was fully shown")), RetryCount(Run), Input.RetriesBefore);
		bOk &= Test.TestNotNull(*What(TEXT("the result menu is still open")), FindResultMenu(Run));
		return bOk;
	}

	// Presses the left mouse button on the middle of a widget, through Slate as a player's click.
	void ClickWidget(const APlayerController& Controller, const UWidget& Widget)
	{
		const FVector2D Spot = FVector2D(Widget.GetCachedGeometry().GetAbsolutePositionAtCoordinates(FVector2f(0.5f, 0.5f)));
		const uint32 User = Controller.GetLocalPlayer()->GetSlateUser()->GetUserIndex();
		FSlateApplication& Slate = FSlateApplication::Get();
		const TSet<FKey> Pressed = { EKeys::LeftMouseButton };
		Slate.ProcessMouseButtonDownEvent(nullptr, FPointerEvent(User, FSlateApplication::CursorPointerIndex, Spot, Spot, Pressed, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
		Slate.ProcessMouseButtonUpEvent(FPointerEvent(User, FSlateApplication::CursorPointerIndex, Spot, Spot, TSet<FKey>(), EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke clicked %s at %s"), *Widget.GetName(), *Spot.ToString());
	}

	bool IsResultBandComing(const FRun& Run)
	{
		const ABFHUD* HUD = FindHUD(Run);
		const UBFResultMenuViewModel* ViewModel = HUD ? HUD->GetResultMenu() : nullptr;
		return ViewModel && ViewModel->IsOpen() && ViewModel->GetPromptOpacity() > 0.f;
	}

	// Q-021: after the retry nothing of the result menu stays on screen and the fight HUD is back.
	bool CheckResultMenuGone(FAutomationTestBase& Test, const FRun& Run, const TCHAR* When)
	{
		const auto What = [When](const FString& Text) { return FString::Printf(TEXT("%s: %s"), When, *Text); };
		const ABFHUD* HUD = FindHUD(Run);
		const UBFResultMenuViewModel* ViewModel = HUD ? HUD->GetResultMenu() : nullptr;
		const UUserWidget* PlayerHUD = HUD ? HUD->GetPlayerHUDWidget() : nullptr;
		const UImage* Blackout = Run.ResultBlackout.Get();
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke result menu gone %s blackout_vm=%.3f blackout_drawn=%d hud=%s"), When, ViewModel ? ViewModel->GetBlackoutOpacity() : -1.f,
			IsInSlateWindow(Blackout) ? 1 : 0, PlayerHUD ? *UEnum::GetValueAsString(PlayerHUD->GetVisibility()) : TEXT("none"));
		bool bOk = Test.TestTrue(*What(TEXT("the run saw the result menu's black image")), Run.ResultBlackout.IsValid() || Run.ResultBlackout.IsStale());
		bOk &= Test.TestFalse(*What(TEXT("the black image is no longer drawn")), IsInSlateWindow(Blackout));
		bOk &= Test.TestTrue(*What(TEXT("the result menu's blackout is cleared")), ViewModel && !ViewModel->IsOpen() && ViewModel->GetBlackoutOpacity() == 0.f);
		bOk &= Test.TestTrue(*What(TEXT("the fight HUD is shown again")), PlayerHUD && PlayerHUD->IsVisible());
		return bOk;
	}

	int32 MenuCount(const FRun& Run)
	{
		const ABFHUD* HUD = FindHUD(Run);
		const UBFMenuLayer* Layer = HUD ? HUD->GetMenuLayer() : nullptr;
		return Layer ? Layer->GetMenuCount() : -1;
	}

	// For a wait until the banner leaves the screen. The menus are counted while the banner shows and in the frame that ends it. A frame as
	// long as the menu's delay can end the banner and open the menu at once, so such a frame is not counted.
	bool WatchBanner(FRun& Run)
	{
		if (!IsBannerOnScreen(Run))
		{
			const float FrameSeconds = Run.World.IsValid() ? Run.World->GetDeltaSeconds() : 0.f;
			Run.BannerWatch.LongestFrameSeconds = FMath::Max(Run.BannerWatch.LongestFrameSeconds, FrameSeconds);
			const ABFHUD* HUD = FindHUD(Run);
			const UBFResultSettings* Settings = HUD ? HUD->ResultSettings.Get() : nullptr;
			const bool bEndedInThisFrame = Run.BannerWatch.Looks > 0 && GFrameCounter == Run.BannerWatch.LastLookFrame + 1;
			if (bEndedInThisFrame && Settings && FrameSeconds < Settings->MenuDelaySeconds)
			{
				Run.BannerWatch.LastLookFrame = 0;
				Run.BannerWatch.Menus = FMath::Max(Run.BannerWatch.Menus, MenuCount(Run));
				UE_LOG(LogBossFight, Log, TEXT("BFSmoke banner ended in this frame menus=%d frame=%.4f menu_delay=%.4f"), MenuCount(Run), FrameSeconds, Settings->MenuDelaySeconds);
			}
			return false;
		}
		++Run.BannerWatch.Looks;
		Run.BannerWatch.LastLookFrame = GFrameCounter;
		Run.BannerWatch.Menus = FMath::Max(Run.BannerWatch.Menus, MenuCount(Run));
		return true;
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

	// The retry put the run back to its start (Q-004, Q-005): the same world, the player at the player start with full HP and Flask, one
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
		// A stick held through the death walks the player on from the next frame, farther in a longer one. So the place is taken in the
		// retry's own call, and here the player is no farther than it could have walked since with the stick still held.
		Test.TestEqual(TEXT("The retry that placed the player"), Run.RetrySeen, ExpectedRetries);
		Test.TestTrue(FString::Printf(TEXT("The retry puts the player at the player start (off by %.1f cm, limit %.0f)"), Run.PlayerOffsetAtRetry, LocationTolerance),
			Run.PlayerOffsetAtRetry >= 0.f && Run.PlayerOffsetAtRetry <= LocationTolerance);
		const float PlayerOffset = FVector::Dist(Player->GetActorLocation(), Run.PlayerStartLocation);
		const float WalkedSeconds = Player->GetMoveInput().IsZero() ? 0.f : static_cast<float>(World->GetTimeSeconds() - Run.RetryWorldSeconds);
		const float OffsetLimit = LocationTolerance + Player->GetCharacterMovement()->GetMaxSpeed() * WalkedSeconds;
		Test.TestTrue(FString::Printf(TEXT("The player is still by the player start (off by %.1f cm, limit %.1f)"), PlayerOffset, OffsetLimit), PlayerOffset <= OffsetLimit);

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

		UE_LOG(LogBossFight, Log, TEXT("BFSmoke after retry retries=%d death_to_check=%.2f player_offset_at_retry=%.1f player_offset=%.1f/%.1f player_hp=%.2f/%.2f flask=%.0f/%.0f dragon_offset=%.1f dragon_hp=%.2f/%.2f dragon_states=%s"),
			Flow ? Flow->GetRetryCount() : -1, FPlatformTime::Seconds() - Run.KilledAt, Run.PlayerOffsetAtRetry, PlayerOffset, OffsetLimit, HP(*PlayerASC), MaxHP(*PlayerASC), Flask, MaxFlask, DragonOffset,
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

// Q-174: a fire halves the resolution of the translucency, and it must not leave the level or PIE that way.
namespace BFSmokeTestFire
{
	using namespace BFSmokeTestData;

	float GetPercentage()
	{
		return IConsoleManager::Get().FindConsoleVariable(TEXT("r.SeparateTranslucencyScreenPercentage"))->GetFloat();
	}

	bool Begin(FAutomationTestBase& Test)
	{
		const UWorld* World = FindPIEWorld();
		UBFFireResolutionSubsystem* Resolution = World ? World->GetSubsystem<UBFFireResolutionSubsystem>() : nullptr;
		if (!Test.TestNotNull(TEXT("The level has the fire's resolution"), Resolution))
		{
			return false;
		}
		Resolution->BeginFire(BFGameplayTags::GameplayCue_Dragon_BackJumpBreath, *Resolution, {});
		return Test.TestEqual(TEXT("The resolution of the translucency in a fire"), GetPercentage(), 50.f);
	}

	bool CheckGone(FAutomationTestBase& Test, const TCHAR* When)
	{
		return Test.TestEqual(FString::Printf(TEXT("%s: the resolution of the translucency"), When), GetPercentage(), 100.f);
	}
}

// The banners' sounds (Q-024): what the HUD asks for, in order, and what the audio device then plays. -nullrhi still has a device.
namespace BFSmokeTestResultSound
{
	using namespace BFSmokeTestData;

	const FName DeathSound(TEXT("SW_UI_Result_Death"));
	const FName VictorySound(TEXT("SW_UI_Result_Victory"));
	// The sounds the death had before the banner's: the voice, the knee and the fall.
	const FName PlayerDeathSounds[] = { TEXT("SW_Player_Death_Voice"), TEXT("SW_Player_Death_Knee"), TEXT("SW_Player_Death_Fall") };
	const TCHAR* const PlayVictory = TEXT("Play SW_UI_Result_Victory");
	const TCHAR* const PlayDeath = TEXT("Play SW_UI_Result_Death");
	const TCHAR* const MapLoad = TEXT("MapLoad");
	// The device moves a fade on once a frame, by the length of the frame before, and ends it in the frame where one more such step would finish
	// it (FVolumeFader::Update). So the fade is measured in the device's steps and not by when the sound is gone, which depends on the frames.
	constexpr double FadeTolerance = 0.02;
	constexpr double MaxSecondsAfterFade = 1.0;

	FString Fade(const FName& Sound) { return FString::Printf(TEXT("Fade %s %.2f"), *Sound.ToString(), ResultSettingsAsset().SoundFadeOutSeconds); }
	FString FadeVictory() { return Fade(VictorySound); }
	FString FadeDeath() { return Fade(DeathSound); }

	void Listen(const FRun& Run)
	{
		const UWorld* World = FindPIEWorld();
		FAudioDevice* Device = World ? World->GetAudioDeviceRaw() : nullptr;
		if (!Device)
		{
			return;
		}
		FAudioThread::RunCommandOnAudioThread([Device, Heard = Run.Heard, Reach = FApp::GetCurrentTime() + FApp::GetDeltaTime()]()
		{
			TSet<FName> Now;
			for (const FActiveSound* Sound : Device->GetActiveSounds())
			{
				if (const USoundBase* Asset = Sound ? Sound->GetSound() : nullptr)
				{
					Now.Add(Asset->GetFName());
				}
			}
			const double Seconds = FPlatformTime::Seconds();
			FScopeLock Lock(&Heard->Lock);
			for (const FName& Name : Now)
			{
				Heard->LastHeardAt.Add(Name, Seconds);
				Heard->FadeReach.Add(Name, Reach);
			}
			Heard->Now = MoveTemp(Now);
		});
	}

	bool IsPlaying(const FRun& Run, FName Sound)
	{
		FScopeLock Lock(&Run.Heard->Lock);
		return Run.Heard->Now.Contains(Sound);
	}

	double LastHeardAt(const FRun& Run, FName Sound)
	{
		FScopeLock Lock(&Run.Heard->Lock);
		const double* Seconds = Run.Heard->LastHeardAt.Find(Sound);
		return Seconds ? *Seconds : 0.0;
	}

	double FadeReach(const FRun& Run, FName Sound)
	{
		FScopeLock Lock(&Run.Heard->Lock);
		const double* Seconds = Run.Heard->FadeReach.Find(Sound);
		return Seconds ? *Seconds : 0.0;
	}

	// The banners' sounds did this and nothing else since the last look, in this order. The run goes on after a failure.
	void Check(FAutomationTestBase& Test, FRun& Run, const FString& What, const TArray<FString>& Expected)
	{
		const FString Got = FString::Join(Run.ResultSounds, TEXT(", "));
		Run.ResultSounds.Reset();
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke result sounds %s: [%s]"), *What, *Got);
		Test.TestEqual(What + TEXT(": the banner sounds"), Got, FString::Join(Expected, TEXT(", ")));
	}

	void AddCheck(FAutomationTestBase& Test, const TSharedRef<FRun>& Run, const FString& What, const TArray<FString>& Expected)
	{
		AddStep(Run, [&Test, Run, What, Expected]()
		{
			Check(Test, *Run, What, Expected);
			return true;
		});
	}

	// The victory sound ends about when the result menu first takes a choice, so there the fade of its last moment may or may not come.
	void AddCheckAroundMenu(FAutomationTestBase& Test, const TSharedRef<FRun>& Run, const FString& What, const TArray<FString>& Expected)
	{
		AddStep(Run, [&Test, Run, What, Expected]()
		{
			Run->ResultSounds.Remove(FadeVictory());
			Check(Test, *Run, What, Expected);
			return true;
		});
	}

	void AddWaitForSound(FAutomationTestBase& Test, const TSharedRef<FRun>& Run, const FString& What, FName Sound)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(Test, Run, FString::Printf(TEXT("the audio device plays %s (%s)"), *Sound.ToString(), *What), StateTimeout, [Run, Sound]() { return IsPlaying(*Run, Sound); }));
	}

	// The device plays the sound to the end of its fade and no longer.
	void AddFadeCheck(FAutomationTestBase& Test, const TSharedRef<FRun>& Run, const FString& What, FName Sound)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(Test, Run, FString::Printf(TEXT("the faded %s leaves the audio device (%s)"), *Sound.ToString(), *What), StateTimeout, [Run, Sound]() { return !IsPlaying(*Run, Sound); }));
		AddStep(Run, [&Test, Run, What, Sound]()
		{
			const double Heard = LastHeardAt(*Run, Sound) - Run->ResultSoundFadingAt;
			const double Faded = FadeReach(*Run, Sound) - Run->ResultSoundFadingFrom;
			UE_LOG(LogBossFight, Log, TEXT("BFSmoke fade %s %s heard=%.3f faded=%.3f"), *What, *Sound.ToString(), Heard, Faded);
			Test.TestTrue(FString::Printf(TEXT("%s: %s plays on through its fade and then ends (heard %.3f s, faded %.3f s)"), *What, *Sound.ToString(), Heard, Faded),
				Faded >= ResultSettingsAsset().SoundFadeOutSeconds - FadeTolerance && Heard <= ResultSettingsAsset().SoundFadeOutSeconds + MaxSecondsAfterFade);
			return true;
		});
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
	// The player stays clean this much longer than a held dodge button takes to sprint, and for this many of the button's repeats.
	constexpr double StillCleanMargin = 0.1;
	constexpr uint64 StillCleanFrames = 10;
	// Outlasts the death sequence, so only a retry that removes it clears it.
	constexpr float LeftoverEffectSeconds = 60.f;
	// The lock-on target stands this far ahead of where the player dies, toward the dragon. The dragon is out of lock-on reach from
	// the player start, and a lock that the distance breaks would hide a death that leaves the lock on.
	constexpr float TargetAhead = 800.f;
	constexpr float TargetHeight = 100.f;
	// Sideways, so the held stick does not walk the player toward the dragon.
	const FVector2D MoveRight(1.f, 0.f);

	// How the guard and dodge buttons are held. Through the first death an injected input stands for them (Q-012), so the retry itself has
	// them to clear: the menu after a death takes a held key off the player input. Through the pause menu's restart and a later death's menu
	// they are pad buttons held down with Slate key events, which repeat every frame as a held pad button does: the restart works on the
	// keys, and an injected input never goes through them.
	enum class EButtons : uint8
	{
		Injected,
		Keys,
	};

	struct FState
	{
		~FState() { StopRepeats(); }

		void StopRepeats()
		{
			if (RepeatHandle.IsValid())
			{
				FTSTicker::RemoveTicker(RepeatHandle);
				RepeatHandle.Reset();
			}
		}

		TWeakObjectPtr<const UInputAction> GuardAction;
		TWeakObjectPtr<const UInputAction> DodgeAction;
		TWeakObjectPtr<const UInputAction> MoveAction;
		TWeakObjectPtr<AActor> LockOnTarget;
		FGameplayTagContainer StartTags;
		TArray<FActiveGameplayEffectHandle> StartEffects;
		FActiveGameplayEffectHandle LeftoverEffect;
		double CleanSince = 0.0;
		uint64 CleanFrame = 0;
		uint64 ReleasedFrame = 0;
		EButtons Buttons = EButtons::Injected;
		FKey GuardKey;
		FKey DodgeKey;
		// The keys held down now, which repeat every frame, and the Slate user that holds them.
		TSet<FKey> HeldKeys;
		int32 SlateUser = 0;
		FTSTicker::FDelegateHandle RepeatHandle;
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

	// The first pad button the player's mapping context gives the action.
	FKey FindPadKey(const ABFPlayerCharacter& Player, const TWeakObjectPtr<const UInputAction>& Action)
	{
		if (const UInputMappingContext* Context = Player.DefaultMappingContext.Get())
		{
			for (const FEnhancedActionKeyMapping& Mapping : Context->GetMappings())
			{
				if (Mapping.Action == Action.Get() && Mapping.Key.IsGamepadKey() && Mapping.Key.IsDigital())
				{
					return Mapping.Key;
				}
			}
		}
		return FKey();
	}

	void SendKeyDown(int32 SlateUser, const FKey& Key, bool bRepeat)
	{
		FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(Key, FModifierKeysState(), SlateUser, bRepeat, 0, 0));
	}

	// Presses the key and keeps it down: from the next frame on it repeats every frame, under a menu and while the world is paused too.
	void HoldKey(FState& State, const FKey& Key)
	{
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke leftover hold key %s"), *Key.ToString());
		SendKeyDown(State.SlateUser, Key, false);
		State.HeldKeys.Add(Key);
		if (!State.RepeatHandle.IsValid())
		{
			State.RepeatHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([&State](float)
			{
				for (const FKey& Held : State.HeldKeys)
				{
					SendKeyDown(State.SlateUser, Held, true);
				}
				return true;
			}));
		}
	}

	void LetGoKey(FState& State, const FKey& Key)
	{
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke leftover let go of key %s"), *Key.ToString());
		State.HeldKeys.Remove(Key);
		FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(Key, FModifierKeysState(), State.SlateUser, false, 0, 0));
		if (State.HeldKeys.IsEmpty())
		{
			State.StopRepeats();
		}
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

	bool IsGuardHeld(const ABFPlayerCharacter& Player, const FState& State)
	{
		return State.Buttons == EButtons::Keys ? State.HeldKeys.Contains(State.GuardKey) : IsHeld(Player, State.GuardAction);
	}

	bool IsDodgeHeld(const ABFPlayerCharacter& Player, const FState& State)
	{
		return State.Buttons == EButtons::Keys ? State.HeldKeys.Contains(State.DodgeKey) : IsHeld(Player, State.DodgeAction);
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
			Player.GetLockOn()->IsLockedOn() ? *GetNameSafe(Player.GetLockOn()->GetTarget()) : TEXT("none"), IsGuardHeld(Player, State) ? 1 : 0,
			IsDodgeHeld(Player, State) ? 1 : 0, IsHeld(Player, State.MoveAction) ? 1 : 0);
	}

	bool Has(const FRun& Run, const FGameplayTag& Tag)
	{
		const ABFPlayerCharacter* Player = Run.Player.Get();
		return Player && Player->GetAbilitySystemComponent()->HasMatchingGameplayTag(Tag);
	}

	// Stands the player where it will die, facing a lock-on target put up ahead, records what a clean player has, and starts holding
	// the dodge key with the stick, so the long press sprints.
	bool StartHolding(FAutomationTestBase& Test, FRun& Run, FState& State, EButtons Buttons = EButtons::Injected)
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
		State.Buttons = Buttons;
		if (Buttons == EButtons::Keys)
		{
			State.GuardKey = FindPadKey(*Player, State.GuardAction);
			State.DodgeKey = FindPadKey(*Player, State.DodgeAction);
			const APlayerController* Controller = Cast<APlayerController>(Player->GetController());
			if (!Test.TestTrue(FString::Printf(TEXT("IMC_Player has pad buttons for the guard (%s) and the dodge (%s)"), *State.GuardKey.ToString(), *State.DodgeKey.ToString()),
				State.GuardKey.IsValid() && State.DodgeKey.IsValid()) || !Test.TestNotNull(TEXT("The player has a controller with a Slate user"), Controller))
			{
				return false;
			}
			State.SlateUser = Controller->GetLocalPlayer()->GetSlateUser()->GetUserIndex();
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
		if (Buttons == EButtons::Keys)
		{
			HoldKey(State, State.DodgeKey);
		}
		else
		{
			Hold(*Input, State.DodgeAction, FInputActionValue(true));
		}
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
		if (State.Buttons == EButtons::Keys)
		{
			HoldKey(State, State.GuardKey);
		}
		else
		{
			Hold(*Input, State.GuardAction, FInputActionValue(true));
		}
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
			& Test.TestTrue(TEXT("Before the death: the guard, dodge and move inputs are held"), IsGuardHeld(*Player, State) && IsDodgeHeld(*Player, State)
				&& IsHeld(*Player, State.MoveAction));
	}

	// Q-012. The guard, dodge and move inputs are still held from before the death or the restart.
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
		Test.TestTrue(What(FString::Printf(TEXT("the player owns the tags it had before the setup (owns [%s], had [%s])"), *Tags.ToStringSimple(),
			*State.StartTags.ToStringSimple())), Tags == State.StartTags);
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
		Test.TestFalse(What(TEXT("the guard key held through it does not raise the guard")), Tags.HasTag(BFGameplayTags::State_Guard));
		Test.TestFalse(What(TEXT("the dodge key held through it does not sprint")), Tags.HasTag(BFGameplayTags::State_Sprint));
		return Test.TestTrue(What(TEXT("the guard, dodge and move inputs are still held")), IsGuardHeld(*Player, State) && IsDodgeHeld(*Player, State)
			&& IsHeld(*Player, State.MoveAction));
	}

	void StartClean(const FRun& Run, FState& State)
	{
		State.CleanSince = Run.World.IsValid() ? Run.World->GetTimeSeconds() : 0.0;
		State.CleanFrame = GFrameCounter;
	}

	void AddWaitWhileClean(FAutomationTestBase& Test, const TSharedRef<FRun>& Run, const TSharedRef<FState>& State, const TCHAR* When)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(Test, Run, FString::Printf(TEXT("the held buttons repeat for longer than a long press (%s)"), When), WaitTimeout, [Run, State]()
		{
			const ABFPlayerCharacter* Player = Run->Player.Get();
			return Run->World.IsValid() && Player && GFrameCounter >= State->CleanFrame + StillCleanFrames
				&& Run->World->GetTimeSeconds() - State->CleanSince >= Player->InputConfig->DodgeLongPressSeconds + StillCleanMargin;
		}));
	}

	bool ReleaseAll(FAutomationTestBase& Test, FRun& Run, FState& State)
	{
		ABFPlayerCharacter* Player = Run.Player.Get();
		UEnhancedInputLocalPlayerSubsystem* Input = Player ? FindInput(*Player) : nullptr;
		if (!Test.TestNotNull(TEXT("The player's input is there to let go"), Input))
		{
			return false;
		}
		if (State.Buttons == EButtons::Keys)
		{
			for (const FKey& Key : State.HeldKeys.Array())
			{
				LetGoKey(State, Key);
			}
		}
		else
		{
			Release(*Input, State.GuardAction);
			Release(*Input, State.DodgeAction);
		}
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

	// Q-006 on the started Title map. Points the run at the Title world.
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
		if (!Test.TestNotNull(What(TEXT("the title HUD has the title settings")), Settings) || !Test.TestNotNull(What(TEXT("the title screen is there")), Screen)
			|| !Test.TestNotNull(What(TEXT("the title screen has its start button")), Screen->GetStartButton())
			|| !Test.TestNotNull(What(TEXT("the title screen has its quit button")), Screen->GetQuitButton()))
		{
			return false;
		}
		const bool bStart = Test.TestEqual(What(TEXT("the start label is the data asset's")), Screen->GetStartButton()->GetLabel().ToString(), Settings->StartLabel.ToString());
		const bool bQuit = Test.TestEqual(What(TEXT("the quit label is the data asset's")), Screen->GetQuitButton()->GetLabel().ToString(), Settings->QuitLabel.ToString());
		return Test.TestTrue(What(TEXT("the title screen is in the viewport")), Screen->IsVisible() && Screen->GetCachedWidget().IsValid()) && bStart && bQuit;
	}
}

// The pause menu (Q-007): opened and closed with the gamepad's Menu button, which IA_Pause maps with Esc. The editor takes Esc as its
// own stop key while the game has the input, so a press of Esc in PIE ends PIE (2026-12-19, PIE run); the test presses the Menu button.
namespace BFSmokeTestPause
{
	using namespace BFSmokeTestData;

	const FKey& PauseKey() { return EKeys::Gamepad_Special_Right; }
	// The gamepad's B, the key of UI.Action.Back.
	const FKey& BackKey() { return EKeys::Gamepad_FaceButton_Right; }
	// Where an empty spot of the game viewport is, as a fraction of its size: by the left edge, half way down, beside the menu panel.
	const FVector2D EmptySpot(0.03, 0.5);
	// World time the run must flow after the menu closes.
	constexpr double FlowSeconds = 0.2;
	// Frames a refused press waits, so a menu the press would open has had its push and the router its tick.
	constexpr uint64 RefusedFrames = 5;
	// Throws the player and the dragon up before the pause, so a world that keeps ticking under the menu moves them. The menu's input
	// config ignores the move input, so a walking player would stop under a menu that does not pause.
	constexpr float PlayerLaunchSpeed = 500.f;
	constexpr float DragonLaunchSpeed = 700.f;
	constexpr float MovingSpeed = 50.f;

	// What the run looked like when the menu was ready.
	struct FState
	{
		double WorldSeconds = 0.0;
		FVector PlayerLocation = FVector::ZeroVector;
		FVector DragonLocation = FVector::ZeroVector;
		uint64 Frame = 0;
		TWeakObjectPtr<const UInputAction> MoveAction;
	};

	UBFPauseMenuWidget* FindPauseMenu(const FRun& Run)
	{
		const ABFHUD* HUD = FindHUD(Run);
		return HUD ? HUD->GetPauseMenuWidget() : nullptr;
	}

	UBFControlsGuideWidget* FindControlsGuide(const FRun& Run)
	{
		const ABFHUD* HUD = FindHUD(Run);
		return HUD ? HUD->GetControlsGuideWidget() : nullptr;
	}

	UCommonActivatableWidget* TopMenu(const FRun& Run)
	{
		const ABFHUD* HUD = FindHUD(Run);
		const UBFMenuLayer* Layer = HUD ? HUD->GetMenuLayer() : nullptr;
		return Layer ? Layer->GetTopMenu() : nullptr;
	}

	bool IsWorldPaused(const FRun& Run)
	{
		const UWorld* World = Run.World.Get();
		return World && World->IsPaused();
	}

	// The menu is the top of the menu layer, takes the input and has the focus on the given button.
	bool IsPauseMenuReady(const FRun& Run, UBFTextButton* (UBFPauseMenuWidget::*Button)() const)
	{
		UBFPauseMenuWidget* Menu = FindPauseMenu(Run);
		return Menu && Menu->IsActivated() && TopMenu(Run) == Menu && InputModeName(Run) == TEXT("Menu") && HasFocus((Menu->*Button)(), FindController(Run));
	}

	bool IsPauseMenuReady(const FRun& Run)
	{
		return IsPauseMenuReady(Run, &UBFPauseMenuWidget::GetContinueButton);
	}

	// The menu left the menu layer, the world runs and the game has the input again.
	bool IsPauseClosed(const FRun& Run)
	{
		const ABFHUD* HUD = FindHUD(Run);
		return HUD && !HUD->IsPauseMenuOpen() && MenuCount(Run) == 0 && !IsWorldPaused(Run) && InputModeName(Run) == TEXT("Game");
	}

	bool Press(FAutomationTestBase& Test, const FRun& Run, const FKey& Key, const TCHAR* When)
	{
		APlayerController* Controller = FindController(Run);
		if (!Test.TestNotNull(FString::Printf(TEXT("%s: a player controller is there to press %s"), When, *Key.ToString()), Controller))
		{
			return false;
		}
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pause press %s key=%s input=%s menus=%d paused=%d"), When, *Key.ToString(), *InputModeName(Run), MenuCount(Run),
			IsWorldPaused(Run) ? 1 : 0);
		PressKey(*Controller, Key);
		return true;
	}

	// Presses keys between the choice that opens a map and the load. None may act: the sound check after the travel sees each one that did.
	void AddPressesBeforeMapLoad(FAutomationTestBase& Test, const TSharedRef<FRun>& Run, const TCHAR* Map, bool bPaused, const TCHAR* When)
	{
		AddStep(Run, [&Test, Run, Map, bPaused, When]()
		{
			const UWorld* World = FindStartedPIEWorld(Map);
			if (!Test.TestNotNull(FString::Printf(TEXT("%s: the map load has not started yet"), When), World))
			{
				return false;
			}
			APlayerController* Controller = World->GetFirstPlayerController();
			for (const FKey& Key : { EKeys::Down, EKeys::Left, EKeys::Enter, PauseKey() })
			{
				PressKey(*Controller, Key);
			}
			return Test.TestEqual(FString::Printf(TEXT("%s: the world is paused until the map opens"), When), World->IsPaused(), bPaused);
		});
	}

	// A key held down: the press, then repeats while it stays down, then the release. A pad button and a keyboard key both repeat while
	// held (Slate key events with the repeat flag).
	bool KeyDown(FAutomationTestBase& Test, const FRun& Run, const FKey& Key, bool bRepeat, const TCHAR* When)
	{
		APlayerController* Controller = FindController(Run);
		if (!Test.TestNotNull(FString::Printf(TEXT("%s: a player controller is there to hold %s"), When, *Key.ToString()), Controller))
		{
			return false;
		}
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pause key down %s key=%s repeat=%d input=%s menus=%d paused=%d"), When, *Key.ToString(), bRepeat ? 1 : 0, *InputModeName(Run),
			MenuCount(Run), IsWorldPaused(Run) ? 1 : 0);
		const FKeyEvent Event(Key, FModifierKeysState(), Controller->GetLocalPlayer()->GetSlateUser()->GetUserIndex(), bRepeat, 0, 0);
		FSlateApplication::Get().ProcessKeyDownEvent(Event);
		PinCursor();
		return true;
	}

	bool KeyUp(FAutomationTestBase& Test, const FRun& Run, const FKey& Key, const TCHAR* When)
	{
		APlayerController* Controller = FindController(Run);
		if (!Test.TestNotNull(FString::Printf(TEXT("%s: a player controller is there to let go of %s"), When, *Key.ToString()), Controller))
		{
			return false;
		}
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pause key up %s key=%s input=%s menus=%d paused=%d"), When, *Key.ToString(), *InputModeName(Run), MenuCount(Run), IsWorldPaused(Run) ? 1 : 0);
		const FKeyEvent Event(Key, FModifierKeysState(), Controller->GetLocalPlayer()->GetSlateUser()->GetUserIndex(), false, 0, 0);
		FSlateApplication::Get().ProcessKeyUpEvent(Event);
		PinCursor();
		return true;
	}

	// A pad button with no use in the menu. Its press switches CommonUI from the mouse to the pad.
	const FKey& UnusedPadKey() { return EKeys::Gamepad_LeftThumbstick; }

	bool IsUsingPad(const FRun& Run)
	{
		const APlayerController* Controller = FindController(Run);
		const UCommonInputSubsystem* Input = Controller ? UCommonInputSubsystem::Get(Controller->GetLocalPlayer()) : nullptr;
		return Input && Input->GetCurrentInputType() == ECommonInputType::Gamepad;
	}

	// The menu is open over a frozen run: the world is paused, the game takes no input, and the menu shows the data asset's labels.
	bool CheckOpen(FAutomationTestBase& Test, const FRun& Run, FState& State, const TCHAR* When)
	{
		const auto What = [When](const FString& Text) { return FString::Printf(TEXT("%s: %s"), When, *Text); };
		const ABFHUD* HUD = FindHUD(Run);
		const UBFPauseMenuWidget* Menu = FindPauseMenu(Run);
		const UBFPauseMenuSettings* Settings = HUD ? HUD->PauseSettings.Get() : nullptr;
		const UCommonUIActionRouterBase* Router = FindRouter(Run);
		const UWorld* World = Run.World.Get();
		const ABFPlayerCharacter* Player = Run.Player.Get();
		const ABFBossCharacter* Dragon = Run.Dragon.Get();
		if (!Test.TestNotNull(What(TEXT("the pause menu is there")), Menu) || !Test.TestNotNull(What(TEXT("the HUD has the pause settings")), Settings)
			|| !Test.TestNotNull(What(TEXT("the player has the action router")), Router) || !Test.TestNotNull(What(TEXT("the world is there")), World)
			|| !Test.TestNotNull(What(TEXT("the player is there")), Player) || !Test.TestNotNull(What(TEXT("the dragon is there")), Dragon))
		{
			return false;
		}
		State.WorldSeconds = World->GetTimeSeconds();
		State.PlayerLocation = Player->GetActorLocation();
		State.DragonLocation = Dragon->GetActorLocation();
		State.Frame = GFrameCounter;
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pause open %s world_seconds=%.4f paused=%d input=%s menus=%d player_speed=%.1f dragon_velocity=%s"), When, State.WorldSeconds,
			World->IsPaused() ? 1 : 0, *InputModeName(Run), MenuCount(Run), Player->GetVelocity().Size(), *Dragon->GetVelocity().ToCompactString());

		Test.TestTrue(What(TEXT("the world is paused")), World->IsPaused());
		Test.TestEqual(What(TEXT("menus on the menu layer")), MenuCount(Run), 1);
		Test.TestFalse(What(TEXT("the game takes no input while the pause menu is open")), Router->CanProcessNormalGameInput());
		const UUserWidget* PlayerHUD = HUD->GetPlayerHUDWidget();
		Test.TestTrue(What(TEXT("the player HUD is hidden under the pause menu")), PlayerHUD && !PlayerHUD->IsVisible());
		Test.TestTrue(What(TEXT("the pause menu is in the viewport")), Menu->IsVisible() && Menu->GetCachedWidget().IsValid());
		Test.TestTrue(What(TEXT("the pause menu bound UI.Action.Pause and UI.Action.Back on the press and on the release")), Menu->HasActionBindings());
		const bool bContinue = Test.TestEqual(What(TEXT("the continue label is the data asset's")), Menu->GetContinueButton()->GetLabel().ToString(), Settings->ContinueLabel.ToString());
		const bool bRestart = Test.TestEqual(What(TEXT("the restart label is the data asset's")), Menu->GetRestartButton()->GetLabel().ToString(), Settings->RestartLabel.ToString());
		const bool bControls = Test.TestEqual(What(TEXT("the controls label is the data asset's")), Menu->GetControlsButton()->GetLabel().ToString(), Settings->ControlsLabel.ToString());
		const bool bTitle = Test.TestEqual(What(TEXT("the title label is the data asset's")), Menu->GetTitleButton()->GetLabel().ToString(), Settings->TitleLabel.ToString());
		return bContinue && bRestart && bControls && bTitle;
	}

	// Nothing moved while the menu was open (Q-007).
	bool CheckFrozen(FAutomationTestBase& Test, const FRun& Run, const FState& State, const TCHAR* When)
	{
		const auto What = [When](const FString& Text) { return FString::Printf(TEXT("%s: %s"), When, *Text); };
		const UWorld* World = Run.World.Get();
		const ABFPlayerCharacter* Player = Run.Player.Get();
		const ABFBossCharacter* Dragon = Run.Dragon.Get();
		if (!Test.TestNotNull(What(TEXT("the world is there")), World) || !Test.TestNotNull(What(TEXT("the player is there")), Player)
			|| !Test.TestNotNull(What(TEXT("the dragon is there")), Dragon))
		{
			return false;
		}
		const double WorldPassed = World->GetTimeSeconds() - State.WorldSeconds;
		const float PlayerMoved = FVector::Dist(Player->GetActorLocation(), State.PlayerLocation);
		const float DragonMoved = FVector::Dist(Dragon->GetActorLocation(), State.DragonLocation);
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pause frozen %s frames=%llu world_passed=%.4f player_moved=%.3f dragon_moved=%.3f paused=%d"), When,
			GFrameCounter - State.Frame, WorldPassed, PlayerMoved, DragonMoved, World->IsPaused() ? 1 : 0);
		Test.TestTrue(What(TEXT("the run went on rendering frames while paused")), GFrameCounter >= State.Frame + RefusedFrames);
		Test.TestTrue(What(TEXT("the world is still paused")), World->IsPaused());
		const bool bTime = Test.TestEqual(What(TEXT("world time passed under the menu")), WorldPassed, 0.0);
		const bool bPlayer = Test.TestTrue(What(FString::Printf(TEXT("the player did not move (%.3f cm)"), PlayerMoved)), PlayerMoved < KINDA_SMALL_NUMBER);
		const bool bDragon = Test.TestTrue(What(FString::Printf(TEXT("the dragon did not move (%.3f cm)"), DragonMoved)), DragonMoved < KINDA_SMALL_NUMBER);
		return bTime && bPlayer && bDragon;
	}

	// The menu is gone and the run is the game's again.
	bool CheckClosed(FAutomationTestBase& Test, const FRun& Run, const TCHAR* When)
	{
		const auto What = [When](const FString& Text) { return FString::Printf(TEXT("%s: %s"), When, *Text); };
		const ABFHUD* HUD = FindHUD(Run);
		const UCommonUIActionRouterBase* Router = FindRouter(Run);
		if (!Test.TestNotNull(What(TEXT("the game HUD is there")), HUD) || !Test.TestNotNull(What(TEXT("the player has the action router")), Router))
		{
			return false;
		}
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pause closed %s paused=%d input=%s menus=%d"), When, IsWorldPaused(Run) ? 1 : 0, *InputModeName(Run), MenuCount(Run));
		const UUserWidget* PlayerHUD = HUD->GetPlayerHUDWidget();
		Test.TestTrue(What(TEXT("the player HUD is back")), PlayerHUD && PlayerHUD->IsVisible());
		const bool bPaused = Test.TestFalse(What(TEXT("the world is not paused")), IsWorldPaused(Run));
		const bool bMenus = Test.TestEqual(What(TEXT("menus on the menu layer")), MenuCount(Run), 0);
		const bool bInput = Test.TestEqual(What(TEXT("the input is back with the game")), InputModeName(Run), FString(TEXT("Game")));
		const bool bGame = Test.TestTrue(What(TEXT("the game takes input again")), Router->CanProcessNormalGameInput());
		return bPaused && bMenus && bInput && bGame;
	}

	// The pause key and the HUD's own open both did nothing: no pause menu, no pause, the menus that were open still open.
	bool CheckRefused(FAutomationTestBase& Test, const FRun& Run, int32 ExpectedMenus, const TCHAR* When)
	{
		const auto What = [When](const FString& Text) { return FString::Printf(TEXT("%s: %s"), When, *Text); };
		ABFHUD* HUD = FindHUD(Run);
		if (!Test.TestNotNull(What(TEXT("the game HUD is there")), HUD))
		{
			return false;
		}
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pause refused %s open=%d paused=%d menus=%d input=%s"), When, HUD->IsPauseMenuOpen() ? 1 : 0, IsWorldPaused(Run) ? 1 : 0,
			MenuCount(Run), *InputModeName(Run));
		const bool bKey = Test.TestFalse(What(TEXT("the pause key opened no pause menu")), HUD->IsPauseMenuOpen());
		const bool bPaused = Test.TestFalse(What(TEXT("the world is not paused")), IsWorldPaused(Run));
		const bool bOpen = Test.TestFalse(What(TEXT("the HUD refuses to open the pause menu")), HUD->TryOpenPauseMenu());
		const bool bStill = Test.TestFalse(What(TEXT("still no pause menu and no pause after the refused open")), HUD->IsPauseMenuOpen() || IsWorldPaused(Run));
		const bool bMenus = Test.TestEqual(What(TEXT("menus on the menu layer")), MenuCount(Run), ExpectedMenus);
		return bKey && bPaused && bOpen && bStill && bMenus;
	}

	// Q-007: the guide has one row per action of the player's mapping context, in its order, each with the action's description
	// and the action's keys, the gamepad keys drawn as the settings' Xbox buttons.
	bool CheckControlsGuide(FAutomationTestBase& Test, const FRun& Run)
	{
		const ABFHUD* HUD = FindHUD(Run);
		const UBFControlsGuideWidget* Guide = FindControlsGuide(Run);
		const ABFPlayerCharacter* Player = Run.Player.Get();
		const UInputMappingContext* Context = Player ? Player->DefaultMappingContext.Get() : nullptr;
		const UBFPauseMenuSettings* Settings = HUD ? HUD->PauseSettings.Get() : nullptr;
		if (!Test.TestNotNull(TEXT("The controls guide is there"), Guide) || !Test.TestNotNull(TEXT("The player has its mapping context"), Context)
			|| !Test.TestNotNull(TEXT("The HUD has the pause settings"), Settings))
		{
			return false;
		}
		struct FExpectedRow
		{
			const UInputAction* Action = nullptr;
			TArray<FKey> KeyboardKeys;
			TArray<FKey> GamepadKeys;
		};
		TArray<FExpectedRow> Expected;
		for (const FEnhancedActionKeyMapping& Mapping : Context->GetMappings())
		{
			if (!Mapping.Action)
			{
				continue;
			}
			FExpectedRow* Row = Expected.FindByPredicate([&Mapping](const FExpectedRow& Each) { return Each.Action == Mapping.Action; });
			if (!Row)
			{
				Row = &Expected.AddDefaulted_GetRef();
				Row->Action = Mapping.Action;
			}
			(Mapping.Key.IsGamepadKey() ? Row->GamepadKeys : Row->KeyboardKeys).AddUnique(Mapping.Key);
		}
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke controls guide rows=%d actions=%d mappings=%d"), Guide->GetRowCount(), Expected.Num(), Context->GetMappings().Num());
		Test.TestTrue(TEXT("The controls guide is in the viewport"), Guide->IsVisible() && Guide->GetCachedWidget().IsValid());
		Test.TestTrue(TEXT("The world is still paused under the controls guide"), IsWorldPaused(Run));
		if (!Test.TestEqual(TEXT("Controls guide rows (one per action of IMC_Player)"), Guide->GetRowCount(), Expected.Num()))
		{
			return false;
		}
		const auto TableLabel = [Settings](const FKey& Key)
		{
			const FBFKeyGlyph* Glyph = Settings->KeyGlyphs.FindByPredicate([&Key](const FBFKeyGlyph& Each) { return Each.Key == Key; });
			return Glyph ? Glyph->Label.ToString() : FString();
		};
		bool bRows = true;
		for (int32 Index = 0; Index < Expected.Num(); ++Index)
		{
			const FExpectedRow& Want = Expected[Index];
			const UBFControlsGuideRowWidget* Row = Guide->GetRow(Index);
			if (!Test.TestNotNull(FString::Printf(TEXT("Controls guide row %d is there"), Index), Row))
			{
				return false;
			}
			const FString Action = Row->GetActionName().ToString();
			const TArray<FText> Keyboard = Row->GetKeyboardLabels();
			const TArray<FText> Gamepad = Row->GetGamepadLabels();
			const auto Join = [](const TArray<FText>& Labels) { return FString::JoinBy(Labels, TEXT(" "), [](const FText& Label) { return Label.ToString(); }); };
			UE_LOG(LogBossFight, Log, TEXT("BFSmoke controls guide row %d action=%s name='%s' keyboard=[%s] gamepad=[%s]"), Index, *GetNameSafe(Want.Action), *Action, *Join(Keyboard),
				*Join(Gamepad));
			const FString Name = FString::Printf(TEXT("Controls guide row %d (%s)"), Index, *GetNameSafe(Want.Action));
			bRows &= Test.TestFalse(Name + TEXT(": the action has a description"), Want.Action->ActionDescription.IsEmpty());
			bRows &= Test.TestEqual(Name + TEXT(": the name is the action's description"), Action, Want.Action->ActionDescription.ToString());
			if (Test.TestEqual(Name + TEXT(": keyboard and mouse keys"), Keyboard.Num(), Want.KeyboardKeys.Num()))
			{
				// Q-015: every keyboard and mouse key is written without a key cap, labelled by the settings' table or else by the engine,
				// and a separator stands between two keys.
				const TArray<const UBFKeyGlyphWidget*> Glyphs = Row->GetKeyboardGlyphs();
				for (int32 Key = 0; Key < Glyphs.Num(); ++Key)
				{
					const FKey& Mapped = Want.KeyboardKeys[Key];
					const FString KeyName = FString::Printf(TEXT("%s: %s"), *Name, *Mapped.ToString());
					const FString TableText = TableLabel(Mapped);
					bRows &= Test.TestFalse(KeyName + TEXT(" has no key cap"), Glyphs[Key]->HasPicture());
					bRows &= Test.TestEqual(KeyName + TEXT(": the label"), Keyboard[Key].ToString(), TableText.IsEmpty() ? Mapped.GetDisplayName(false).ToString() : TableText);
				}
				const TArray<const UTextBlock*> Separators = Row->GetKeyboardSeparators();
				UE_LOG(LogBossFight, Log, TEXT("BFSmoke controls guide row %d keyboard separators=%d '%s'"), Index, Separators.Num(), *Row->KeySeparator.ToString());
				bRows &= Test.TestFalse(Name + TEXT(": the row has a key separator"), Row->KeySeparator.IsEmpty());
				bRows &= Test.TestEqual(Name + TEXT(": a separator between each two keyboard and mouse keys"), Separators.Num(), FMath::Max(Glyphs.Num() - 1, 0));
				for (const UTextBlock* Separator : Separators)
				{
					bRows &= Test.TestEqual(Name + TEXT(": the separator's text"), Separator->GetText().ToString(), Row->KeySeparator.ToString());
				}
			}
			else
			{
				bRows = false;
			}
			if (Test.TestEqual(Name + TEXT(": gamepad keys"), Gamepad.Num(), Want.GamepadKeys.Num()))
			{
				// Q-018: gamepad buttons stay on their pictures, with no separator.
				bRows &= Test.TestEqual(Name + TEXT(": no separator between gamepad buttons"), Row->GetGamepadSeparators().Num(), 0);
				const TArray<const UBFKeyGlyphWidget*> GamepadGlyphs = Row->GetGamepadGlyphs();
				for (int32 Key = 0; Key < Gamepad.Num(); ++Key)
				{
					const FString Label = TableLabel(Want.GamepadKeys[Key]);
					bRows &= Test.TestTrue(FString::Printf(TEXT("%s: %s is on its picture"), *Name, *Want.GamepadKeys[Key].ToString()),
						GamepadGlyphs.IsValidIndex(Key) && GamepadGlyphs[Key]->HasPicture());
					bRows &= Test.TestFalse(FString::Printf(TEXT("%s: the settings draw %s as an Xbox button"), *Name, *Want.GamepadKeys[Key].ToString()), Label.IsEmpty());
					bRows &= Test.TestEqual(FString::Printf(TEXT("%s: the label of %s"), *Name, *Want.GamepadKeys[Key].ToString()), Gamepad[Key].ToString(), Label);
				}
			}
			else
			{
				bRows = false;
			}
		}
		return bRows;
	}
}

// Q-022: every menu has exactly one selected button, the one with the keyboard and gamepad focus. The mouse selects by moving, and nothing
// but another button takes the selection away.
namespace BFSmokeTestMenu
{
	using namespace BFSmokeTestData;

	// Slate makes up cursor moves for two frames after an input, and a lost focus comes back a frame later.
	constexpr uint64 SettleFrames = 4;

	struct FMenu
	{
		FString When;
		TFunction<UUserWidget*()> Find;
		TFunction<UBFTextButton*()> First;
		// Null for a menu with one button.
		TFunction<UBFTextButton*()> Second;
		// From the first to the second and back.
		FKey Next;
		FKey Previous;
		FKey PadPrevious;
	};

	TArray<UBFTextButton*> FindButtons(const UUserWidget& Menu)
	{
		TArray<UBFTextButton*> Buttons;
		Menu.WidgetTree->ForEachWidget([&Buttons](UWidget* Widget)
		{
			if (UBFTextButton* Button = Cast<UBFTextButton>(Widget))
			{
				Buttons.Add(Button);
			}
		});
		return Buttons;
	}

	// Expected is the one button that is selected and the one with the focus. The run goes on after a failure, to see every rule.
	bool CheckSelected(FAutomationTestBase& Test, const FRun& Run, const UUserWidget* Menu, const UBFTextButton* Expected, const FString& What)
	{
		APlayerController* Controller = FindController(Run);
		if (!Test.TestNotNull(What + TEXT(": the menu is there"), Menu) || !Test.TestNotNull(What + TEXT(": the button is there"), Expected)
			|| !Test.TestNotNull(What + TEXT(": the player controller is there"), Controller))
		{
			return false;
		}
		FString Selected;
		FString Focused;
		FString Hovered;
		for (const UBFTextButton* Button : FindButtons(*Menu))
		{
			Selected += Button->GetSelected() ? Button->GetName() + TEXT(" ") : FString();
			Focused += HasFocus(Button, Controller) ? Button->GetName() + TEXT(" ") : FString();
			Hovered += Button->IsHovered() ? Button->GetName() + TEXT(" ") : FString();
		}
		const TSharedPtr<SWidget> FocusedWidget = FSlateApplication::Get().GetUserFocusedWidget(Controller->GetLocalPlayer()->GetSlateUser()->GetUserIndex());
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke menu %s: selected=[%s] focused=[%s] hovered=[%s] focus_widget=%s pad=%d"), *What, *Selected, *Focused, *Hovered,
			FocusedWidget ? *FocusedWidget->GetTypeAsString() : TEXT("none"), BFSmokeTestPause::IsUsingPad(Run) ? 1 : 0);
		Test.TestEqual(What + TEXT(": the selected buttons"), Selected, Expected->GetName() + TEXT(" "));
		Test.TestEqual(What + TEXT(": the buttons with the focus"), Focused, Expected->GetName() + TEXT(" "));
		return true;
	}

	FVector2D SpotOn(const UWidget& Widget, const FVector2f& Coordinates = FVector2f(0.5f, 0.5f))
	{
		return FVector2D(Widget.GetCachedGeometry().GetAbsolutePositionAtCoordinates(Coordinates)).RoundToVector();
	}

	// A click on the middle of the button reaches it.
	bool IsClickable(const UBFTextButton& Button)
	{
		FSlateApplication& Slate = FSlateApplication::Get();
		const TSharedPtr<SWidget> Widget = Button.GetCachedWidget();
		return Widget && Slate.LocateWindowUnderMouse(SpotOn(Button), Slate.GetInteractiveTopLevelWindows()).ContainsWidget(Widget.Get());
	}

	// A spot of the viewport with no button.
	FVector2D EmptySpotOf(const FRun& Run)
	{
		const UWorld* World = Run.World.Get();
		const UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
		const TSharedPtr<SViewport> Widget = Viewport ? Viewport->GetGameViewportWidget() : nullptr;
		if (!Widget)
		{
			return FVector2D::ZeroVector;
		}
		const FGeometry& Geometry = Widget->GetTickSpaceGeometry();
		return FVector2D(Geometry.LocalToAbsolute(FVector2f(Geometry.GetLocalSize() * FVector2f(BFSmokeTestPause::EmptySpot)))).RoundToVector();
	}

	// The mouse moves to the spot, as the PC reports it.
	void MoveMouse(const FRun& Run, const FVector2D& Spot)
	{
		const uint32 User = FindController(Run)->GetLocalPlayer()->GetSlateUser()->GetUserIndex();
		PinCursor();
		const FVector2D From = *TestCursorPosition;
		FSlateApplication::Get().GetCursorUser()->SetCursorPosition(Spot);
		PinCursor();
		FSlateApplication::Get().ProcessMouseMoveEvent(
			FPointerEvent(User, FSlateApplication::CursorPointerIndex, Spot, From, TSet<FKey>(), EKeys::Invalid, 0.f, FModifierKeysState()));
		PinCursor();
	}

	// Presses or lets go of a mouse button where the cursor is.
	void PressMouse(const FRun& Run, const FKey& Button, bool bDown)
	{
		const uint32 User = FindController(Run)->GetLocalPlayer()->GetSlateUser()->GetUserIndex();
		PinCursor();
		const FVector2D Spot = *TestCursorPosition;
		const FPointerEvent Event(User, FSlateApplication::CursorPointerIndex, Spot, Spot, bDown ? TSet<FKey>({ Button }) : TSet<FKey>(), Button, 0.f, FModifierKeysState());
		FSlateApplication& Slate = FSlateApplication::Get();
		bDown ? Slate.ProcessMouseButtonDownEvent(nullptr, Event) : Slate.ProcessMouseButtonUpEvent(Event);
		PinCursor();
	}

	void ClickMouse(const FRun& Run, const FKey& Button)
	{
		PressMouse(Run, Button, true);
		PressMouse(Run, Button, false);
	}

	void FocusViewport(const FRun& Run)
	{
		FSlateApplication::Get().SetUserFocusToGameViewport(FindController(Run)->GetLocalPlayer()->GetSlateUser()->GetUserIndex(), EFocusCause::Mouse);
	}

	void Settle(FAutomationTestBase& Test, const TSharedRef<FRun>& Run, const FString& What)
	{
		const TSharedRef<uint64> Frame = MakeShared<uint64>(0);
		AddStep(Run, [Frame]() { *Frame = GFrameCounter; return true; });
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(Test, Run, FString::Printf(TEXT("a few frames after %s"), *What), StateTimeout, [Frame]() { return GFrameCounter >= *Frame + SettleFrames; }));
	}

	const TCHAR* SoundName(EBFMenuSound Which)
	{
		switch (Which)
		{
		case EBFMenuSound::Open:
			return TEXT("Open");
		case EBFMenuSound::Move:
			return TEXT("Move");
		case EBFMenuSound::Confirm:
			return TEXT("Confirm");
		case EBFMenuSound::Cancel:
			return TEXT("Cancel");
		}
		return TEXT("unknown");
	}

	// The menus played these sounds and no other since the last look, in this order (Q-023). The run goes on after a failure.
	void CheckSounds(FAutomationTestBase& Test, FRun& Run, const FString& What, const TCHAR* Expected)
	{
		const FString Played = FString::Join(Run.MenuSounds, TEXT(" "));
		Run.MenuSounds.Reset();
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke menu sounds %s: [%s]"), *What, *Played);
		Test.TestEqual(What + TEXT(": the menu sounds"), Played, FString(Expected));
	}

	void AddSoundCheck(FAutomationTestBase& Test, const TSharedRef<FRun>& Run, const FString& What, const TCHAR* Expected)
	{
		AddStep(Run, [&Test, Run, What, Expected]()
		{
			CheckSounds(Test, *Run, What, Expected);
			return true;
		});
	}

	// An input, the button that is the only selected one after it, and the menu sounds it plays. The button is null while the focus is meant
	// to be away.
	struct FInput
	{
		TFunction<void()> Do;
		TFunction<UBFTextButton*()> Expected;
		const TCHAR* Sounds = TEXT("");
	};

	// One rule: put the cursor beside the buttons and the focus on Start, do the inputs, and look at the selection after each.
	void AddRule(FAutomationTestBase& Test, const TSharedRef<FRun>& Run, const FMenu& Menu, const TCHAR* Rule, TFunction<UBFTextButton*()> Start, const TArray<FInput>& Inputs)
	{
		const FString What = FString::Printf(TEXT("%s, %s"), *Menu.When, Rule);
		AddStep(Run, [&Test, Run, What, Start]()
		{
			UBFTextButton* Button = Start();
			APlayerController* Controller = FindController(*Run);
			if (!Test.TestNotNull(What + TEXT(": the button to start on is there"), Button) || !Test.TestNotNull(What + TEXT(": the player controller is there"), Controller))
			{
				return false;
			}
			// CommonUI passes over the first move after the pad moved the cursor, and the next one switches the input to the mouse.
			MoveMouse(*Run, EmptySpotOf(*Run) + FVector2D(2.0, 0.0));
			MoveMouse(*Run, EmptySpotOf(*Run));
			Button->SetUserFocus(Controller);
			return true;
		});
		Settle(Test, Run, What + TEXT(": the start"));
		AddStep(Run, [&Test, Run, Menu, What, Start]()
		{
			Run->MenuSounds.Reset();
			return CheckSelected(Test, *Run, Menu.Find(), Start(), What + TEXT(", the start"));
		});
		for (int32 Index = 0; Index < Inputs.Num(); ++Index)
		{
			const FString Input = FString::Printf(TEXT("%s, input %d of %d"), *What, Index + 1, Inputs.Num());
			AddStep(Run, [Do = Inputs[Index].Do]() { Do(); return true; });
			Settle(Test, Run, Input);
			AddSoundCheck(Test, Run, Input, Inputs[Index].Sounds);
			if (Inputs[Index].Expected)
			{
				AddStep(Run, [&Test, Run, Menu, Input, Expected = Inputs[Index].Expected]() { return CheckSelected(Test, *Run, Menu.Find(), Expected(), Input); });
			}
		}
	}

	void AddRules(FAutomationTestBase& Test, const TSharedRef<FRun>& Run, const FMenu& Menu)
	{
		const auto Key = [Run](const FKey& InKey) -> TFunction<void()> { return [Run, InKey]() { PressKey(*FindController(*Run), InKey); }; };
		const auto Click = [Run](const FKey& Button) -> TFunction<void()> { return [Run, Button]() { ClickMouse(*Run, Button); }; };
		const auto MoveTo = [Run](TFunction<UBFTextButton*()> Button, const FVector2f& At = FVector2f(0.5f, 0.5f)) -> TFunction<void()>
		{
			return [Run, Button, At]() { MoveMouse(*Run, SpotOn(*Button(), At)); };
		};
		const auto Press = [Run](bool bDown) -> TFunction<void()> { return [Run, bDown]() { PressMouse(*Run, EKeys::LeftMouseButton, bDown); }; };
		const TFunction<void()> MoveOff = [Run]() { MoveMouse(*Run, EmptySpotOf(*Run)); };
		const TFunction<void()> LoseToViewport = [Run]() { FocusViewport(*Run); };
		const TFunction<void()> LoseToNothing = [Run]() { FSlateApplication::Get().ClearUserFocus(FindController(*Run)->GetLocalPlayer()->GetSlateUser()->GetUserIndex(), EFocusCause::Cleared); };
		const TFunction<UBFTextButton*()> First = Menu.First;
		// The menu's other button, or its only one.
		const TFunction<UBFTextButton*()> Last = Menu.Second ? Menu.Second : Menu.First;

		const TSharedRef<int32> Clicks = MakeShared<int32>(0);
		AddStep(Run, [&Test, Menu, Clicks]()
		{
			const UUserWidget* Widget = Menu.Find();
			if (!Test.TestNotNull(Menu.When + TEXT(": the menu is there for the selection rules"), Widget))
			{
				return false;
			}
			for (UBFTextButton* Button : FindButtons(*Widget))
			{
				Button->OnClicked().AddLambda([Clicks]() { ++*Clicks; });
			}
			return true;
		});

		AddRule(Test, Run, Menu, TEXT("a left click beside the buttons"), Last, { { Click(EKeys::LeftMouseButton), Last } });
		AddRule(Test, Run, Menu, TEXT("a right click beside the buttons"), Last, { { Click(EKeys::RightMouseButton), Last } });
		AddRule(Test, Run, Menu, TEXT("a middle click beside the buttons"), Last, { { Click(EKeys::MiddleMouseButton), Last } });
		AddRule(Test, Run, Menu, TEXT("the focus goes to the viewport"), Last, { { LoseToViewport, Last } });
		AddRule(Test, Run, Menu, TEXT("the focus leaves the window and comes back"), Last, { { LoseToNothing, nullptr }, { LoseToViewport, Last } });
		AddRule(Test, Run, Menu, TEXT("the mouse leaves the button"), Last, { { MoveTo(Last), Last }, { MoveOff, Last } });
		AddRule(Test, Run, Menu, TEXT("a right click on the selected button"), Last, { { MoveTo(Last), Last }, { Click(EKeys::RightMouseButton), Last } });
		AddRule(Test, Run, Menu, TEXT("the arrow and the d-pad with nowhere to go"), First, { { Key(Menu.Previous), First }, { Key(Menu.PadPrevious), First } });
		AddRule(Test, Run, Menu, TEXT("the input switches to the pad"), Last, { { Key(BFSmokeTestPause::UnusedPadKey()), Last } });
		if (Menu.Second)
		{
			const TFunction<UBFTextButton*()> Second = Menu.Second;
			// The cursor rests on the second button, and the arrow goes on from it. A click on it there does not select it. A move inside it does.
			AddRule(Test, Run, Menu, TEXT("the mouse and the arrow in turn"), First, { { MoveTo(Second), Second, TEXT("Move") }, { Key(Menu.Previous), First, TEXT("Move") },
				{ Click(EKeys::RightMouseButton), First }, { Click(EKeys::MiddleMouseButton), First }, { MoveTo(Second, FVector2f(0.45f, 0.5f)), Second, TEXT("Move") } });
			// A left press selects the button under the cursor. Let go beside it, it chooses nothing, and only then does the move sound.
			AddRule(Test, Run, Menu, TEXT("a left press that leaves the button"), First, { { MoveTo(Second), Second, TEXT("Move") }, { Key(Menu.Previous), First, TEXT("Move") },
				{ Press(true), Second }, { MoveOff, Second }, { Press(false), Second, TEXT("Move") } });
			AddRule(Test, Run, Menu, TEXT("the arrow after a click beside the buttons"), Second, { { Click(EKeys::LeftMouseButton), Second }, { Key(Menu.Previous), First, TEXT("Move") } });
			AddRule(Test, Run, Menu, TEXT("the arrow after the focus came back"), Second, { { LoseToViewport, Second }, { Key(Menu.Previous), First, TEXT("Move") } });
			AddRule(Test, Run, Menu, TEXT("the d-pad after the switch to the pad"), Second,
				{ { Key(BFSmokeTestPause::UnusedPadKey()), Second }, { Key(Menu.PadPrevious), First, TEXT("Move") }, { Key(Menu.Next), Second, TEXT("Move") } });
			// The switch back to the keyboard puts the PC's cursor back where the mouse was left, which is no move of the mouse.
			AddRule(Test, Run, Menu, TEXT("the cursor jumps to the other button with the switch from the pad to the keyboard"), First,
				{ { Key(BFSmokeTestPause::UnusedPadKey()), First }, { [Second, SwitchToKeyboard = Key(EKeys::F9)]()
				{
					FSlateApplication::Get().GetCursorUser()->SetCursorPosition(SpotOn(*Second()));
					PinCursor();
					SwitchToKeyboard();
				}, First } });
			AddRule(Test, Run, Menu, TEXT("back to the first button"), First, {});
		}
		AddStep(Run, [&Test, Menu, Clicks]()
		{
			Test.TestEqual(Menu.When + TEXT(": buttons chosen by the selection rules' inputs"), *Clicks, 0);
			return true;
		});
	}
}

// Q-027: the look through the switches between the mouse, the keyboard and the pad, in a menu and out of one, free and locked on, and the
// mouse and the stick around them.
namespace BFSmokeTestPadSwitch
{
	using namespace BFSmokeTestData;

	// Q-027.
	constexpr double LookTolerance = 0.1;
	// The mouse turns the look by a few degrees, the same after the pause as before it.
	constexpr double MouseStep = 40.0;
	constexpr double MinMouseTurn = 1.0;
	constexpr double SameTurnTolerance = 0.01;
	constexpr double MinStickTurn = 0.5;
	// Locked on, a mouse step this small switches no point.
	constexpr double LockedMouseStep = 1.0;
	// The lock-on camera has come to rest once the look turns this little over this many frames.
	constexpr double RestTolerance = 0.01;
	constexpr uint64 RestFrames = 10;
	// The frames an input takes to reach the look: the viewport adds the mouse moves to the player input once a frame.
	constexpr uint64 SettleFrames = 5;
	const TCHAR* const ShakeClassPath = TEXT("/Game/_BossFight/Dragon/Cues/CS_Dragon_DiveSlam.CS_Dragon_DiveSlam_C");
	constexpr float ShakeScale = 20.f;
	constexpr double MinShake = 3.0;

	struct FState
	{
		FRotator Rotation = FRotator::ZeroRotator;
		double FirstMouseTurn = -1.0;
		uint64 Frame = 0;
		uint64 SettleFrom = 0;
		TWeakObjectPtr<AActor> LockOnTarget;
		FName LockOnPoint;
		TWeakObjectPtr<UCameraShakeBase> Shake;
		double LargestShake = 0.0;
	};

	double TurnBetween(const FRotator& A, const FRotator& B)
	{
		return FMath::Max(FMath::Abs(FRotator::NormalizeAxis(A.Yaw - B.Yaw)), FMath::Abs(FRotator::NormalizeAxis(A.Pitch - B.Pitch)));
	}

	void Remember(const FRun& Run, FState& State)
	{
		const APlayerController* Controller = FindController(Run);
		State.Rotation = Controller ? Controller->GetControlRotation() : FRotator::ZeroRotator;
		State.Frame = GFrameCounter;
	}

	double TurnSince(const FRun& Run, const FState& State)
	{
		const APlayerController* Controller = FindController(Run);
		return Controller ? TurnBetween(Controller->GetControlRotation(), State.Rotation) : -1.0;
	}

	// In a game the PC's cursor is the cursor user's while the mouse is in use, so the switch to the pad gives the user a new stand-in cursor.
	// The test's cursor (PinCursor) is a stand-in already, which the switch would keep.
	void HandCursorToCommonUI()
	{
		FSlateApplication::Get().UsePlatformCursorForCursorUser(true);
	}

	void AddSettle(FAutomationTestBase& Test, const TSharedRef<FRun>& Run, const TSharedRef<FState>& State, const TCHAR* After)
	{
		AddStep(Run, [State]()
		{
			State->SettleFrom = GFrameCounter;
			return true;
		});
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(Test, Run, FString::Printf(TEXT("a few frames after %s"), After), StateTimeout, [State]()
		{
			return GFrameCounter >= State->SettleFrom + SettleFrames;
		}));
	}

	// CommonInput holds the mouse for a second after 30 switches with less than 3 s between them, which only a test does. A pause of the
	// inputs starts its count again.
	void AddInputPause(FAutomationTestBase& Test, const TSharedRef<FRun>& Run)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(Test, Run, TEXT("CommonInput's count of the input switches to start again"), StateTimeout, [Run]()
		{
			const APlayerController* Controller = FindController(*Run);
			const UCommonInputSubsystem* Input = Controller ? UCommonInputSubsystem::Get(Controller->GetLocalPlayer()) : nullptr;
			return Input && !Input->HadAnyChangeOfInputMethodInTheLastThrashingWindow();
		}));
	}

	// An unmapped pad button, pressed while the mouse is in use.
	bool SwitchToPad(FAutomationTestBase& Test, const FRun& Run, FState& State, const TCHAR* When)
	{
		const APlayerController* Controller = FindController(Run);
		if (!Test.TestNotNull(FString::Printf(TEXT("A player controller is there to switch to the pad %s"), When), Controller)
			|| !Test.TestFalse(FString::Printf(TEXT("The mouse is in use before the switch to the pad %s"), When), BFSmokeTestPause::IsUsingPad(Run)))
		{
			return false;
		}
		Remember(Run, State);
		HandCursorToCommonUI();
		const int32 SlateUser = Controller->GetLocalPlayer()->GetSlateUser()->GetUserIndex();
		BFSmokeTestLeftover::SendKeyDown(SlateUser, EKeys::Gamepad_DPad_Up, false);
		FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(EKeys::Gamepad_DPad_Up, FModifierKeysState(), SlateUser, false, 0, 0));
		PinCursor();
		return true;
	}

	// With bPad, the pad is in use (true) or not (false) as well.
	bool CheckLookStays(FAutomationTestBase& Test, const FRun& Run, const FState& State, const TCHAR* When, TOptional<bool> bPad = {})
	{
		const double Turn = TurnSince(Run, State);
		const APlayerController* Controller = FindController(Run);
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pad switch %s turn=%.4f from=%s to=%s pad=%d frames=%llu"), When, Turn, *State.Rotation.ToCompactString(),
			Controller ? *Controller->GetControlRotation().ToCompactString() : TEXT("none"), BFSmokeTestPause::IsUsingPad(Run) ? 1 : 0, GFrameCounter - State.Frame);
		const bool bPadInUse = !bPad || Test.TestEqual(FString::Printf(TEXT("%s: the pad is in use"), When), BFSmokeTestPause::IsUsingPad(Run), *bPad);
		return Test.TestTrue(FString::Printf(TEXT("%s: the look stays within %.1f degrees (turned %.3f)"), When, LookTolerance, Turn), Turn >= 0.0 && Turn <= LookTolerance)
			&& bPadInUse;
	}

	bool MoveMouse(FAutomationTestBase& Test, const FRun& Run, FState& State, const TCHAR* When, double Step = MouseStep)
	{
		if (!Test.TestNotNull(FString::Printf(TEXT("A player controller is there to move the mouse %s"), When), FindController(Run)))
		{
			return false;
		}
		Remember(Run, State);
		PinCursor();
		BFSmokeTestMenu::MoveMouse(Run, *TestCursorPosition + FVector2D(Step, 0.0));
		return true;
	}

	// The mouse turned the look, by as much as the first time.
	bool CheckMouseTurns(FAutomationTestBase& Test, const FRun& Run, FState& State, const TCHAR* When)
	{
		const double Turn = TurnSince(Run, State);
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pad switch %s mouse turn=%.4f first=%.4f pad=%d"), When, Turn, State.FirstMouseTurn, BFSmokeTestPause::IsUsingPad(Run) ? 1 : 0);
		const bool bMouse = Test.TestFalse(FString::Printf(TEXT("%s: the mouse is in use after it moved"), When), BFSmokeTestPause::IsUsingPad(Run));
		if (State.FirstMouseTurn < 0.0)
		{
			State.FirstMouseTurn = Turn;
			return Test.TestTrue(FString::Printf(TEXT("%s: the mouse turns the look (%.3f degrees)"), When, Turn), Turn >= MinMouseTurn) && bMouse;
		}
		return Test.TestEqual(FString::Printf(TEXT("%s: the mouse turns the look as the first time"), When), Turn, State.FirstMouseTurn, SameTurnTolerance) && bMouse;
	}

	bool HoldStick(FAutomationTestBase& Test, const FRun& Run, FState& State, float Value)
	{
		const APlayerController* Controller = FindController(Run);
		if (!Test.TestNotNull(TEXT("A player controller is there to hold the look stick"), Controller))
		{
			return false;
		}
		Remember(Run, State);
		const int32 SlateUser = Controller->GetLocalPlayer()->GetSlateUser()->GetUserIndex();
		FSlateApplication::Get().ProcessAnalogInputEvent(FAnalogInputEvent(EKeys::Gamepad_RightX, FModifierKeysState(), SlateUser, false, 0, 0, Value));
		return true;
	}

	bool CheckStickTurns(FAutomationTestBase& Test, const FRun& Run, const FState& State, const TCHAR* When)
	{
		const double Turn = TurnSince(Run, State);
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pad switch %s stick turn=%.4f frames=%llu"), When, Turn, GFrameCounter - State.Frame);
		return Test.TestTrue(FString::Printf(TEXT("%s: the stick turns the look (%.3f degrees)"), When, Turn), Turn >= MinStickTurn);
	}

	// Stands the player in reach of the lock-on in front of the dragon and looks at it. Where the reach (2500) goes no farther than the
	// dragon's awakening distance (3500, Q-028), the dragon wakes: its awakening plays in place for longer than the checks here and the setup
	// after them, and the pause restart puts it back to sleep.
	bool BringToDragon(FAutomationTestBase& Test, const FRun& Run)
	{
		ABFPlayerCharacter* Player = Run.Player.Get();
		const ABFBossCharacter* Dragon = Run.Dragon.Get();
		APlayerController* Controller = FindController(Run);
		if (!Test.TestNotNull(TEXT("The player is there to lock on to the dragon"), Player) || !Test.TestNotNull(TEXT("The dragon is there to lock on to"), Dragon)
			|| !Test.TestNotNull(TEXT("A player controller is there to lock on"), Controller) || !Test.TestNotNull(TEXT("The player has lock-on settings"), Player->GetLockOn()->Settings.Get()))
		{
			return false;
		}
		const float Reach = Player->GetLockOn()->Settings->MaxDistance;
		const float Awaken = Dragon->GetCombat()->GetSettings()->AwakenDistance;
		const float Distance = Reach > Awaken + 200.f ? 0.5f * (Reach + Awaken) : 0.8f * Reach;
		const FVector FromDragon = (Run.PlayerStartLocation - Dragon->GetActorLocation()).GetSafeNormal2D();
		FVector Spot = Dragon->GetActorLocation() + FromDragon * Distance;
		Spot.Z = Player->GetActorLocation().Z;
		const FRotator Facing(0.f, (-FromDragon).Rotation().Yaw, 0.f);
		Player->TeleportTo(Spot, Facing, false, true);
		Controller->SetControlRotation(Facing);
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pad switch brought to the dragon distance=%.0f reach=%.0f awaken=%.0f"), Distance, Reach, Awaken);
		return true;
	}

	// Presses the Lock-On button of the player's mapping context. The dragon has more than one point, so a mouse delta that reached the
	// lock-on could switch the point.
	bool PressLockOn(FAutomationTestBase& Test, const FRun& Run, FKey& Key)
	{
		ABFPlayerCharacter* Player = Run.Player.Get();
		const ABFBossCharacter* Dragon = Run.Dragon.Get();
		if (!Test.TestNotNull(TEXT("The player is there to lock on to the dragon"), Player))
		{
			return false;
		}
		Key = BFSmokeTestLeftover::FindPadKey(*Player, Player->InputConfig->FindNativeInputAction(BFGameplayTags::InputTag_LockOn));
		if (!Test.TestTrue(FString::Printf(TEXT("IMC_Player has a pad button for the Lock-On (%s)"), *Key.ToString()), Key.IsValid()))
		{
			return false;
		}
		Player->GetLockOn()->ClearLockOn();
		return BFSmokeTestPause::KeyDown(Test, Run, Key, false, TEXT("to lock on to the dragon"));
	}

	bool CheckLockedOnToDragon(FAutomationTestBase& Test, const FRun& Run, const FKey& Key)
	{
		const ABFPlayerCharacter* Player = Run.Player.Get();
		const ABFBossCharacter* Dragon = Run.Dragon.Get();
		if (!Test.TestNotNull(TEXT("The player is there after the Lock-On button"), Player) || !Test.TestNotNull(TEXT("The dragon is there to lock on to"), Dragon))
		{
			return false;
		}
		const UBFLockOnComponent* LockOn = Player->GetLockOn();
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pad switch lock on key=%s target=%s point=%s"), *Key.ToString(), *GetNameSafe(LockOn->GetTarget()), *LockOn->GetPointName().ToString());
		const bool bLocked = Test.TestTrue(TEXT("The Lock-On button locks on to the dragon"), LockOn->IsLockedOn() && LockOn->GetTarget() == Dragon);
		return BFSmokeTestPause::KeyUp(Test, Run, Key, TEXT("that locked on to the dragon")) && bLocked;
	}

	void RememberLockOn(const FRun& Run, FState& State)
	{
		const ABFPlayerCharacter* Player = Run.Player.Get();
		const UBFLockOnComponent* LockOn = Player ? Player->GetLockOn() : nullptr;
		State.LockOnTarget = LockOn ? LockOn->GetTarget() : nullptr;
		State.LockOnPoint = LockOn ? LockOn->GetPointName() : NAME_None;
	}

	bool CheckLockOnStays(FAutomationTestBase& Test, const FRun& Run, const FState& State, const TCHAR* When)
	{
		const ABFPlayerCharacter* Player = Run.Player.Get();
		const UBFLockOnComponent* LockOn = Player ? Player->GetLockOn() : nullptr;
		const FName Point = LockOn ? LockOn->GetPointName() : NAME_None;
		const ABFBossCharacter* Dragon = Run.Dragon.Get();
		const UAnimInstance* DragonAnim = Dragon ? Dragon->GetMesh()->GetAnimInstance() : nullptr;
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pad switch %s lock on target=%s point=%s was=%s/%s dragon=%s montage=%s"), When,
			LockOn ? *GetNameSafe(LockOn->GetTarget()) : TEXT("none"), *Point.ToString(), *GetNameSafe(State.LockOnTarget.Get()), *State.LockOnPoint.ToString(),
			Dragon ? *Dragon->GetActorLocation().ToString() : TEXT("none"), *GetNameSafe(DragonAnim ? DragonAnim->GetCurrentActiveMontage() : nullptr));
		const bool bTarget = Test.TestTrue(FString::Printf(TEXT("%s: the player stays locked on to the same target"), When),
			LockOn && LockOn->IsLockedOn() && State.LockOnTarget.IsValid() && LockOn->GetTarget() == State.LockOnTarget.Get());
		return Test.TestEqual(FString::Printf(TEXT("%s: the lock-on point stays"), When), Point, State.LockOnPoint) && bTarget;
	}

	// How far the shakes alone turn the view: the lock-on camera moves on its own too. The shakes turn the camera where it stands, so they turn the
	// way to a far point as much.
	double MeasureShake(const FRun& Run, const APlayerCameraManager& CameraManager)
	{
		const ABFPlayerCharacter* Player = Run.Player.Get();
		const UBFCameraRequestComponent* Camera = Player ? Player->GetCameraRequest() : nullptr;
		if (!Camera)
		{
			return 0.0;
		}
		constexpr double FarAway = 100000.0;
		const FVector From = CameraManager.GetCameraLocation();
		const FVector Way = CameraManager.GetCameraRotation().Vector();
		return TurnBetween(Way.Rotation(), (Camera->CancelShake(From + Way * FarAway) - From).Rotation());
	}

	bool StartShake(FAutomationTestBase& Test, const FRun& Run, FState& State)
	{
		const APlayerController* Controller = FindController(Run);
		UClass* ShakeClass = LoadClass<UCameraShakeBase>(nullptr, ShakeClassPath);
		if (!Test.TestNotNull(TEXT("A camera manager is there to shake"), Controller ? Controller->PlayerCameraManager.Get() : nullptr) || !Test.TestNotNull(TEXT("The dive's shake loads"), ShakeClass))
		{
			return false;
		}
		Remember(Run, State);
		State.LargestShake = 0.0;
		State.Shake = Controller->PlayerCameraManager->StartCameraShake(ShakeClass, ShakeScale);
		return Test.TestTrue(TEXT("The shake locked on starts"), State.Shake.IsValid());
	}

	// Whether a shake turned the view far enough and is over. Long frames can step over its peaks: a shake that ended below them starts again, and
	// the look is still held against where it was before the first.
	bool WatchShake(const FRun& Run, FState& State)
	{
		const APlayerController* Controller = FindController(Run);
		if (!Controller)
		{
			return false;
		}
		State.LargestShake = FMath::Max(State.LargestShake, MeasureShake(Run, *Controller->PlayerCameraManager));
		if (State.Shake.IsValid() && State.Shake->IsActive())
		{
			return false;
		}
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pad switch a shake ended largest=%.2f"), State.LargestShake);
		if (State.LargestShake >= MinShake)
		{
			return true;
		}
		State.Shake = Controller->PlayerCameraManager->StartCameraShake(LoadClass<UCameraShakeBase>(nullptr, ShakeClassPath), ShakeScale);
		return false;
	}

	// A keyboard key with no use in the game or the menus. Its press switches CommonInput to the mouse and the keyboard.
	bool PressUnusedKey(FAutomationTestBase& Test, const FRun& Run)
	{
		const APlayerController* Controller = FindController(Run);
		if (!Test.TestNotNull(TEXT("A player controller is there to use the keyboard"), Controller))
		{
			return false;
		}
		const int32 SlateUser = Controller->GetLocalPlayer()->GetSlateUser()->GetUserIndex();
		FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(EKeys::ScrollLock, FModifierKeysState(), SlateUser, false, 0, 0));
		FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(EKeys::ScrollLock, FModifierKeysState(), SlateUser, false, 0, 0));
		PinCursor();
		return true;
	}

	// Esc to the player input. In PIE the editor takes an Esc that goes through Slate as its stop key and ends PIE (BFSmokeTestPause). The
	// keyboard is in use already, so the Slate preprocessors would change nothing for the look; the viewport hands the key on the same way.
	bool SendEscToPlayerInput(FAutomationTestBase& Test, const FRun& Run, bool bDown)
	{
		APlayerController* Controller = FindController(Run);
		if (!Test.TestNotNull(TEXT("A player controller is there to take Esc"), Controller))
		{
			return false;
		}
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pad switch Esc %s to the player input pad=%d"), bDown ? TEXT("down") : TEXT("up"), BFSmokeTestPause::IsUsingPad(Run) ? 1 : 0);
		Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Escape, bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f));
		return true;
	}
}

// The result menu after a death (Q-025): it opens as after a victory, and only its buttons end it.
namespace BFSmokeTestDeathMenu
{
	using namespace BFSmokeTestData;

	// The menu opens in the first frame past its time and is first seen a frame or two later, so the longest frame comes on top of this.
	constexpr float OpenTolerance = 0.25f;

	struct FState
	{
		TSharedRef<FResultMenuEarlyInput> EarlyInput = MakeShared<FResultMenuEarlyInput>();
		int32 Retries = -1;
		float OpenedAfterSeconds = -1.f;
	};

	// The rest notify, the timer of the lying body and the end of the dissolve each come up to a frame late.
	constexpr float DissolveLateFrames = 3.f;

	void WatchDissolve(FRun& Run)
	{
		FDissolveWatch& Watch = Run.DissolveWatch;
		const UWorld* World = Run.World.Get();
		const ABFPlayerCharacter* Player = Run.Player.Get();
		if (!World || !Player || Watch.DiedAt < 0.0 || Watch.DissolvedAt >= 0.0 || World->GetTimeSeconds() <= Watch.DiedAt)
		{
			return;
		}
		Watch.LongestFrameSeconds = FMath::Max(Watch.LongestFrameSeconds, World->GetDeltaSeconds());
		if (BFTestDissolve::GetLowestAmount(*Player) >= 1.f)
		{
			Watch.DissolvedAt = World->GetTimeSeconds();
		}
	}

	// The seconds from the death to the end of the dissolve, from the player's own death ability and settings.
	TOptional<float> FindDissolveEndSeconds(const ABFPlayerCharacter& Player)
	{
		const UBFDamageReactionSettings* Settings = Player.DamageReactionSettings;
		for (const FGameplayAbilitySpec& Spec : Player.GetAbilitySystemComponent()->GetActivatableAbilities())
		{
			const UBFDeathAbility* Death = Cast<UBFDeathAbility>(Spec.Ability);
			if (!Settings || !Death || !Death->DeathMontage)
			{
				continue;
			}
			for (const FAnimNotifyEvent& Event : Death->DeathMontage->Notifies)
			{
				const UAnimNotify_PlayMontageNotify* Notify = Cast<UAnimNotify_PlayMontageNotify>(Event.Notify);
				if (Notify && !Death->RestNotifyName.IsNone() && FName(Notify->GetNotifyName()) == Death->RestNotifyName)
				{
					return BFDeathRules::MakeDeathSequence(BFDeathRules::GetRestSeconds(Event.GetTriggerTime(), Death->DeathMontage->RateScale), Settings->LieSeconds,
						Settings->DissolveSeconds).DissolveEndSeconds;
				}
			}
		}
		return {};
	}

	bool CheckDissolvedInTime(FAutomationTestBase& Test, const FRun& Run, const TCHAR* When)
	{
		const FDissolveWatch& Watch = Run.DissolveWatch;
		const ABFPlayerCharacter* Player = Run.Player.Get();
		const TOptional<float> Expected = Player ? FindDissolveEndSeconds(*Player) : TOptional<float>();
		if (!Test.TestTrue(FString::Printf(TEXT("%s: the death ability tells when the dissolve ends"), When), Expected.IsSet())
			|| !Test.TestTrue(FString::Printf(TEXT("%s: the run saw the body dissolve"), When), Watch.DiedAt >= 0.0 && Watch.DissolvedAt >= 0.0))
		{
			return false;
		}
		const float Seconds = static_cast<float>(Watch.DissolvedAt - Watch.DiedAt);
		const float Limit = *Expected + DissolveLateFrames * Watch.LongestFrameSeconds;
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke dissolve watch %s died_at=%.4f dissolved_at=%.4f seconds=%.4f expected=%.4f longest_frame=%.4f limit=%.4f"), When, Watch.DiedAt,
			Watch.DissolvedAt, Seconds, *Expected, Watch.LongestFrameSeconds, Limit);
		return Test.TestTrue(FString::Printf(TEXT("%s: the body has dissolved in time (%.3f s after the death, expected %.3f s, longest frame %.3f s, limit %.3f s)"), When, Seconds,
			*Expected, Watch.LongestFrameSeconds, Limit), Seconds <= Limit);
	}

	// The player is still dead, no retry has started, and the result is the death's and not a victory.
	bool CheckStillDead(FAutomationTestBase& Test, const FRun& Run, int32 Retries, EBFResultPhase Phase, const TCHAR* When, bool bDissolved = false)
	{
		const auto What = [When](const TCHAR* Text) { return FString::Printf(TEXT("%s: %s"), When, Text); };
		const ABFPlayerCharacter* Player = Run.Player.Get();
		const ABFHUD* HUD = FindHUD(Run);
		if (!Test.TestNotNull(What(TEXT("the player is there")), Player) || !Test.TestNotNull(What(TEXT("the HUD is there")), HUD))
		{
			return false;
		}
		const float Dissolved = BFTestDissolve::GetLowestAmount(*Player);
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke still dead %s retries=%d phase=%d phase_seconds=%.2f dissolved=%.3f menus=%d"), When, RetryCount(Run), static_cast<int32>(HUD->GetResultPhase()),
			HUD->GetResultPhaseSeconds(), Dissolved, MenuCount(Run));
		bool bOk = Test.TestTrue(What(TEXT("the player is dead (State.Dead)")), Player->GetAbilitySystemComponent()->HasMatchingGameplayTag(BFGameplayTags::State_Dead));
		bOk &= Test.TestEqual(What(TEXT("no retry started on its own")), RetryCount(Run), Retries);
		bOk &= Test.TestTrue(What(TEXT("the result is the death's")), HUD->GetResultPhase() == Phase);
		if (bDissolved)
		{
			bOk &= Test.TestEqual(What(TEXT("the dead body stays dissolved")), Dissolved, 1.f);
		}
		return bOk;
	}

	// From the death banner on screen to the menu's first choice. The presses in the blackout choose nothing. bDissolved also waits for
	// the body to dissolve, for a death banner that takes its whole time.
	TSharedRef<FState> AddOpens(FAutomationTestBase& Test, const TSharedRef<FRun>& Run, const TCHAR* When, bool bDissolved = false)
	{
		const TSharedRef<FState> State = MakeShared<FState>();
		AddStep(Run, [Run, State]()
		{
			State->Retries = RetryCount(*Run);
			Run->BlackoutWhenMenuOpened = -1.f;
			return true;
		});
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(Test, Run, FString::Printf(TEXT("the death banner is gone (%s)"), When), StateTimeout, [Run, State]()
		{
			return !WatchBanner(*Run);
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(Test, Run, FString::Printf(TEXT("the result menu opens after the death (%s)"), When), StateTimeout, [Run, State]()
		{
			WatchBanner(*Run);
			const ABFHUD* HUD = FindHUD(*Run);
			if (!HUD || !HUD->GetResultMenu() || !HUD->GetResultMenu()->IsOpen())
			{
				return false;
			}
			State->OpenedAfterSeconds = HUD->GetResultPhaseSeconds();
			Run->BlackoutWhenMenuOpened = HUD->GetResultMenu()->GetBlackoutOpacity();
			return true;
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(Test, Run, FString::Printf(TEXT("the result menu after the death is active (%s)"), When), StateTimeout, [Run]()
		{
			const UBFResultMenuWidget* Menu = FindResultMenu(*Run);
			return Menu && Menu->IsActivated();
		}));
		AddStep(Run, [&Test, Run, State, When, bDissolved]()
		{
			const UBFResultSettings* Settings = FindHUD(*Run)->ResultSettings.Get();
			APlayerController* Controller = FindController(*Run);
			if (!Test.TestNotNull(FString::Printf(TEXT("%s: the HUD has the result settings"), When), Settings) || !WatchResultButtons(Test, *Run, State->EarlyInput))
			{
				return false;
			}
			const float Expected = BFResultBannerRules::GetTotalSeconds(Settings->DeathBanner.GetTiming()) + Settings->MenuDelaySeconds;
			bool bOk = Test.TestEqual(FString::Printf(TEXT("%s: no menu is open while the death banner is on screen or as it ends"), When), Run->BannerWatch.Menus, 0);
			bOk &= Test.TestTrue(FString::Printf(TEXT("%s: the menu opens the victory's delay after the banner's end (%.3f s, expected %.3f s, longest frame %.3f s)"), When,
				State->OpenedAfterSeconds, Expected, Run->BannerWatch.LongestFrameSeconds), State->OpenedAfterSeconds >= Expected - OpenTolerance
				&& State->OpenedAfterSeconds <= Expected + OpenTolerance + Run->BannerWatch.LongestFrameSeconds);
			UE_LOG(LogBossFight, Log, TEXT("BFSmoke banner watch %s looks=%d menus=%d longest_frame=%.3f"), When, Run->BannerWatch.Looks, Run->BannerWatch.Menus,
				Run->BannerWatch.LongestFrameSeconds);
			if (bDissolved)
			{
				bOk &= Test.TestTrue(FString::Printf(TEXT("%s: the run saw the death banner"), When), Run->BannerWatch.Looks > 0);
			}
			Run->BannerWatch = {};
			bOk &= CheckResultMenuWaits(Test, *Run, *FString::Printf(TEXT("%s, in the blackout"), When));
			PressKey(*Controller, EKeys::Gamepad_DPad_Right);
			PressKey(*Controller, EKeys::Enter);
			PressKey(*Controller, EKeys::Gamepad_FaceButton_Bottom);
			bOk &= CheckResultMenuWaits(Test, *Run, *FString::Printf(TEXT("%s, after the presses in the blackout"), When));
			return bOk;
		});
		BFSmokeTestMenu::AddSoundCheck(Test, Run, FString::Printf(TEXT("%s, the blackout with its presses"), When), TEXT(""));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(Test, Run, FString::Printf(TEXT("the result menu's band starts to fade in after the death (%s)"), When), StateTimeout, [Run]() { return IsResultBandComing(*Run); }));
		BFSmokeTestMenu::AddSoundCheck(Test, Run, FString::Printf(TEXT("%s, the band starts to fade in"), When), TEXT("Open"));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(Test, Run, FString::Printf(TEXT("the result menu after the death takes the input and focuses its restart button (%s)"), When), StateTimeout, [Run]()
		{
			const UBFResultMenuWidget* Menu = FindResultMenu(*Run);
			return Menu && IsResultPromptShown(*Run) && InputModeName(*Run) == TEXT("Menu") && HasFocus(Menu->GetRetryButton(), FindController(*Run));
		}));
		// The dissolve starts from the frame the fallen body rests in, which long frames of a fast banner put off.
		if (bDissolved)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(Test, Run, FString::Printf(TEXT("the dead body has dissolved (%s)"), When), StateTimeout, [Run]()
			{
				const ABFPlayerCharacter* Player = Run->Player.Get();
				return Player && BFTestDissolve::GetLowestAmount(*Player) >= 1.f;
			}));
			AddStep(Run, [&Test, Run, When]() { return CheckDissolvedInTime(Test, *Run, When); });
		}
		AddStep(Run, [&Test, Run, State, When, bDissolved]()
		{
			bool bOk = CheckResultMenuScreen(Test, *Run, When);
			const UCommonUIActionRouterBase* Router = FindRouter(*Run);
			if (!bOk)
			{
				return false;
			}
			bOk &= CheckResultMenuIgnoredEarlyInput(Test, *Run, *State->EarlyInput, When);
			bOk &= Test.TestEqual(FString::Printf(TEXT("%s: menus on the menu layer"), When), MenuCount(*Run), 1);
			bOk &= Test.TestFalse(FString::Printf(TEXT("%s: the game takes no input while the menu is open"), When), Router && Router->CanProcessNormalGameInput());
			bOk &= CheckStillDead(Test, *Run, State->Retries, EBFResultPhase::DeathMenu, When, bDissolved);
			return bOk;
		});
		return State;
	}

	// Presses the focused restart button with Enter, and waits until the retry has put the run back and the menu is gone.
	void AddRestart(FAutomationTestBase& Test, const TSharedRef<FRun>& Run, const TSharedRef<FState>& State, const TCHAR* When)
	{
		AddStep(Run, [Run]()
		{
			PressKey(*FindController(*Run), EKeys::Enter);
			return true;
		});
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(Test, Run, FString::Printf(TEXT("the retry starts from the menu after the death (%s)"), When), RetryTimeout, [Run, State]()
		{
			return RetryCount(*Run) == State->Retries + 1;
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(Test, Run, FString::Printf(TEXT("the menu is gone and the game has the input after the retry (%s)"), When), StateTimeout, [Run]()
		{
			return MenuCount(*Run) == 0 && InputModeName(*Run) == TEXT("Game");
		}));
		AddStep(Run, [&Test, Run, When]()
		{
			const FString What = FString::Printf(TEXT("%s, after the restart"), When);
			const ABFHUD* HUD = FindHUD(*Run);
			const bool bGone = CheckResultMenuGone(Test, *Run, *What);
			const bool bBanner = Test.TestFalse(What + TEXT(": no banner is on screen"), IsBannerOnScreen(*Run));
			return Test.TestTrue(What + TEXT(": no result is left"), HUD && HUD->GetResultPhase() == EBFResultPhase::None) && bGone && bBanner;
		});
		BFSmokeTestMenu::AddSoundCheck(Test, Run, FString::Printf(TEXT("%s, the restart chosen"), When), TEXT("Confirm"));
	}
}

// The battle music (Q-082) on the real map: the game mode's cue, and what the audio device then plays.
namespace BFSmokeTestMusic
{
	using namespace BFSmokeTestData;

	const FName Sound(TEXT("MS_Music"));

	bool IsCue(const FRun& Run, EBFMusicCue Cue)
	{
		const UWorld* World = Run.World.Get();
		const ABFGameMode* GameMode = World ? World->GetAuthGameMode<ABFGameMode>() : nullptr;
		return GameMode && GameMode->GetBattleMusic()->GetCue() == Cue;
	}

	void AddWait(FAutomationTestBase& Test, const TSharedRef<FRun>& Run, const TCHAR* What, EBFMusicCue Cue)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(Test, Run, What, StateTimeout, [Run, Cue]()
		{
			return IsCue(*Run, Cue) && BFSmokeTestResultSound::IsPlaying(*Run, Sound) == BFMusicRules::IsPlaying(Cue);
		}));
	}

	const UBFMusicComponent* FindTitleMusic()
	{
		const UWorld* World = FindStartedPIEWorld(TitleMap);
		const ABFTitleHUD* HUD = World ? Cast<ABFTitleHUD>(World->GetFirstPlayerController()->GetHUD()) : nullptr;
		return HUD ? HUD->GetTitleMusic() : nullptr;
	}

	void AddTitleWait(FAutomationTestBase& Test, const TSharedRef<FRun>& Run, const TCHAR* What)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(Test, Run, What, StateTimeout, []()
		{
			const UBFMusicComponent* Music = FindTitleMusic();
			return Music && Music->GetCue() == EBFMusicCue::Play && Music->GetMusic() && Music->GetMusic()->IsPlaying();
		}));
	}

	// The title's music plays its fade to the end over the load of the fight's map. A sound the load's garbage collection cuts never reports
	// that it finished.
	TSharedRef<bool> WatchTitleMusicFinish()
	{
		TSharedRef<bool> bFinished = MakeShared<bool>(false);
		if (const UBFMusicComponent* Music = FindTitleMusic(); Music && Music->GetMusic())
		{
			Music->GetMusic()->OnAudioFinishedNative.AddLambda([bFinished](UAudioComponent*) { *bFinished = true; });
		}
		return bFinished;
	}

	// The music of a victory that began at DiedAt ends as the death's does. A slow frame ends a fade late, so the limit is halfway to the
	// victory's fade.
	void AddDeathFadeCheck(FAutomationTestBase& Test, const TSharedRef<FRun>& Run, const TSharedRef<double>& DiedAt)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(Test, Run, TEXT("the battle music leaves the audio device after the death in the victory's fade"), StateTimeout, [Run]()
		{
			return IsCue(*Run, EBFMusicCue::Death) && !BFSmokeTestResultSound::IsPlaying(*Run, Sound);
		}));
		AddStep(Run, [&Test, Run, DiedAt]()
		{
			const UBFMusicSettings& Settings = *Run->World->GetAuthGameMode<ABFGameMode>()->GetBattleMusic()->Settings;
			const double Heard = BFSmokeTestResultSound::LastHeardAt(*Run, Sound) - *DiedAt;
			const double Limit = (Settings.DeathFadeSeconds + Settings.VictoryFadeSeconds) * 0.5;
			UE_LOG(LogBossFight, Log, TEXT("BFSmoke music after the death in the victory's fade heard=%.3f limit=%.3f"), Heard, Limit);
			Test.TestTrue(FString::Printf(TEXT("A death shortens the victory's music fade (heard %.3f s, death fade %.3f s, limit %.3f s)"), Heard, Settings.DeathFadeSeconds, Limit),
				Heard < Limit);
			return true;
		});
	}
}

// The boss intro (Q-008) on the real map, with a real viewport and real keys: what BossFight.Intro.Flow cannot see.
namespace BFSmokeTestIntro
{
	using namespace BFSmokeTestData;

	// This much inside the distance where the dragon notices the player.
	constexpr float NearMargin = 200.f;
	constexpr float PhaseTimeout = 20.f;

	struct FState
	{
		TWeakObjectPtr<AActor> GameView;
		float ControlYaw = 0.f;
		uint64 Frame = 0;
		// The boss wakes there, before the fight shows.
		bool bMusicBehindBlack = false;
	};

	UBFIntroSubsystem* Find(const FRun& Run)
	{
		const UWorld* World = Run.World.Get();
		return World ? World->GetSubsystem<UBFIntroSubsystem>() : nullptr;
	}

	bool IsIn(const FRun& Run, EBFIntroPhase Phase)
	{
		const UBFIntroSubsystem* Intro = Find(Run);
		return Intro && Intro->GetPhase() == Phase;
	}

	FString Describe(const FRun& Run)
	{
		const UBFIntroSubsystem* Intro = Find(Run);
		const APlayerController* Controller = FindController(Run);
		return FString::Printf(TEXT("phase=%d darkness=%.2f view=%s dragon=%s"), Intro ? static_cast<int32>(Intro->GetPhase()) : -1, Intro ? Intro->GetDarkness() : -1.f,
			*GetNameSafe(Controller ? Controller->GetViewTarget() : nullptr), *DragonStates(Run));
	}

	// Stands the player in front of the sleeping dragon and looks at it.
	void BringNear(const FRun& Run)
	{
		ABFPlayerCharacter& Player = *Run.Player;
		const FVector FromDragon = (Run.PlayerStartLocation - Run.DragonStartLocation).GetSafeNormal2D();
		FVector Spot = Run.DragonStartLocation + FromDragon * (Run.Dragon->GetCombat()->GetSettings()->AwakenDistance - NearMargin);
		Spot.Z = Player.GetActorLocation().Z;
		Player.TeleportTo(Spot, FRotator(0.f, (-FromDragon).Rotation().Yaw, 0.f), false, true);
	}

	// While the player waits: no input, no HUD, no bar, no menu, and the lock-on as it was.
	void CheckHeld(FAutomationTestBase& Test, const FRun& Run, const FState& State, const TCHAR* When)
	{
		const ABFHUD* HUD = FindHUD(Run);
		const ABFPlayerCharacter* Player = Run.Player.Get();
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke intro %s %s"), When, *Describe(Run));
		if (!Test.TestNotNull(FString::Printf(TEXT("%s: the HUD is there"), When), HUD) || !Test.TestNotNull(FString::Printf(TEXT("%s: the player is there"), When), Player))
		{
			return;
		}
		Test.TestTrue(FString::Printf(TEXT("%s: the fight HUD is hidden"), When), HUD->IsPlayerHUDHidden() && !HUD->GetPlayerHUDWidget()->IsVisible());
		Test.TestEqual(FString::Printf(TEXT("%s: the boss bar has not come in"), When), HUD->GetBossHealthBar()->GetOpacity(), 0.f);
		Test.TestTrue(FString::Printf(TEXT("%s: no battle music"), When), BFSmokeTestMusic::IsCue(Run, EBFMusicCue::None)
			&& !BFSmokeTestResultSound::IsPlaying(Run, BFSmokeTestMusic::Sound));
		Test.TestFalse(FString::Printf(TEXT("%s: no pause menu and no pause"), When), HUD->IsPauseMenuOpen() || BFSmokeTestPause::IsWorldPaused(Run));
		Test.TestTrue(FString::Printf(TEXT("%s: the held stick does not move the player"), When), Player->GetMoveInput().IsZero());
		Test.TestFalse(FString::Printf(TEXT("%s: the held guard and dodge buttons do nothing"), When), BFSmokeTestLeftover::Has(Run, BFGameplayTags::State_Guard)
			|| BFSmokeTestLeftover::Has(Run, BFGameplayTags::State_Sprint));
		Test.TestTrue(FString::Printf(TEXT("%s: the player is still locked on"), When), Player->GetLockOn()->IsLockedOn());
		Test.TestEqual(FString::Printf(TEXT("%s: the look stays where it was"), When), static_cast<float>(FindController(Run)->GetControlRotation().Yaw), State.ControlYaw, 0.1f);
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
	TestCursorPosition = FVector2D(-10000.0, -10000.0);
	PinCursor();
	const FDelegateHandle PinHandle = FSlateApplication::Get().OnPreTick().AddLambda([Run](float)
	{
		PinCursor();
		BFSmokeTestResultSound::Listen(*Run);
		BFSmokeTestDeathMenu::WatchDissolve(*Run);
		const UWorld* World = FindPIEWorld();
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		const ABFMenuHUD* HUD = Controller ? Cast<ABFMenuHUD>(Controller->GetHUD()) : nullptr;
		const UBFBlackCoverWidget* Cover = HUD ? HUD->GetMapCover() : nullptr;
		Run->bBlackDrawn = Cover && Cover->IsInViewport() && Cover->IsVisible() && Cover->GetRenderOpacity() == 1.f;
		const ABFHUD* FightHUD = Cast<ABFHUD>(HUD);
		if (Run->OpeningWhenLeaving && FightHUD)
		{
			Run->LeastOpeningWhileLeaving = FMath::Min(Run->LeastOpeningWhileLeaving, FightHUD->GetOpeningCover()->GetRenderOpacity());
		}
	});
	const FDelegateHandle ResultSoundPlayedHandle = ABFHUD::OnResultSoundPlayed.AddLambda([Run](const USoundBase& Sound, float)
	{
		Run->ResultSounds.Add(FString::Printf(TEXT("Play %s"), *Sound.GetName()));
	});
	const FDelegateHandle ResultSoundFadingHandle = ABFHUD::OnResultSoundFading.AddLambda([Run](const USoundBase& Sound, float Seconds)
	{
		Run->ResultSounds.Add(FString::Printf(TEXT("Fade %s %.2f"), *Sound.GetName(), Seconds));
		Run->ResultSoundFadingAt = FPlatformTime::Seconds();
		Run->ResultSoundFadingFrom = FApp::GetCurrentTime() - FApp::GetDeltaTime();
	});
	const FDelegateHandle SoundHandle = UBFMenuScreenWidget::OnMenuSound.AddLambda([Run](const UBFMenuScreenWidget&, EBFMenuSound Which)
	{
		Run->MenuSounds.Add(BFSmokeTestMenu::SoundName(Which));
		Run->LastMenuSoundAt = FPlatformTime::Seconds();
	});
	const FDelegateHandle MapLoadHandle = FCoreUObjectDelegates::PreLoadMap.AddLambda([Run](const FString&)
	{
		Run->ResultSounds.Add(BFSmokeTestResultSound::MapLoad);
		if (Run->LastMenuSoundAt > 0.0)
		{
			Run->SoundToMapLoadSeconds.Add(FPlatformTime::Seconds() - Run->LastMenuSoundAt);
			Run->BlackAtMapLoad.Add(Run->bBlackDrawn);
		}
	});
	UE_LOG(LogBossFight, Log, TEXT("BFSmoke begin map=%s skip_headless_drawing=%d->0"), TitleMap, SkipHeadlessDrawingBefore);

	if (!TestTrue(TEXT("The Title map opens"), BFTestPIE::OpenMap(TitleMap)))
	{
		SkipHeadlessDrawing->Set(SkipHeadlessDrawingBefore, ECVF_SetByCode);
		ReleaseCursor(PinHandle);
		ABFHUD::OnResultSoundPlayed.Remove(ResultSoundPlayedHandle);
		ABFHUD::OnResultSoundFading.Remove(ResultSoundFadingHandle);
		UBFMenuScreenWidget::OnMenuSound.Remove(SoundHandle);
		FCoreUObjectDelegates::PreLoadMap.Remove(MapLoadHandle);
		return false;
	}

	// Q-006: the game starts on the Title map: no player character, no game HUD, the title screen on the menu layer with the focus on
	// its start button.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the Title map has started"), TravelTimeout, []() { return FindStartedPIEWorld(TitleMap) != nullptr; }));
	AddStep(Run, [this, Run]() { return BFSmokeTestTitle::CheckTitle(*this, *Run, TEXT("At the start")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the title screen takes the input and focuses its start button"), StateTimeout, [Run]()
	{
		return BFSmokeTestTitle::IsTitleScreenReady(*Run);
	}));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The title screen shows"), TEXT(""));
	BFSmokeTestMusic::AddTitleWait(*this, Run, TEXT("the title music plays"));
	// Q-006: the start button, pressed with an Accept key (Enter), opens the Arena map.
	TSharedRef<TSharedPtr<bool>> TitleMusicFinished = MakeShared<TSharedPtr<bool>>();
	AddStep(Run, [this, Run, TitleMusicFinished]()
	{
		*TitleMusicFinished = BFSmokeTestMusic::WatchTitleMusicFinish();
		const bool bTexts = BFSmokeTestTitle::CheckTitleScreenShowsSettings(*this, *Run, TEXT("At the start"));
		APlayerController* Controller = FindController(*Run);
		if (!bTexts || !TestNotNull(TEXT("The title has a player controller to press start"), Controller))
		{
			return false;
		}
		PressKey(*Controller, EKeys::Enter);
		return true;
	});
	AddStep(Run, [this]()
	{
		const UBFMusicComponent* Music = BFSmokeTestMusic::FindTitleMusic();
		return TestTrue(TEXT("The start button ends the title music at once, before the map load"), Music && Music->GetCue() == EBFMusicCue::None);
	});
	BFSmokeTestPause::AddPressesBeforeMapLoad(*this, Run, TitleMap, false, TEXT("After the start button"));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the start button opens the Arena map with the player character"), TravelTimeout, []()
	{
		const UWorld* World = FindStartedPIEWorld(ArenaMap);
		return World && Cast<ABFPlayerCharacter>(World->GetFirstPlayerController()->GetPawn()) != nullptr;
	}));

	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The start button chosen with Enter"), TEXT("Confirm"));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the title music finishes its fade before the fight shows"), StateTimeout, [TitleMusicFinished]() { return **TitleMusicFinished; }));
	// The real map, its game mode, the player character under the player controller, one dragon.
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
		UBFFightFlowSubsystem* Flow = World->GetSubsystem<UBFFightFlowSubsystem>();
		if (!TestNotNull(TEXT("The Arena map has the fight flow"), Flow))
		{
			return false;
		}
		Flow->OnRetryStarted.AddLambda([Run](int32 Retries)
		{
			const ABFPlayerCharacter* Respawned = Run->Player.Get();
			Run->RetrySeen = Retries;
			Run->PlayerOffsetAtRetry = Respawned ? FVector::Dist(Respawned->GetActorLocation(), Run->PlayerStartLocation) : -1.f;
			Run->RetryWorldSeconds = Run->World.IsValid() ? Run->World->GetTimeSeconds() : 0.0;
		});
		BFTestArenaBoundary::CheckMap(*this, *World);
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

	// Q-007: the Menu button opens the pause menu over a moving run (the player walks on the held stick, the dragon flies up from a
	// throw), and under it the world's time stands and neither moves. The same button closes the menu and
	// the time flows again.
	TSharedRef<BFSmokeTestPause::FState> Pause = MakeShared<BFSmokeTestPause::FState>();
	AddStep(Run, [this, Run, Pause]()
	{
		ABFPlayerCharacter* Player = Run->Player.Get();
		ABFBossCharacter* Dragon = Run->Dragon.Get();
		UEnhancedInputLocalPlayerSubsystem* Input = Player ? BFSmokeTestLeftover::FindInput(*Player) : nullptr;
		if (!TestNotNull(TEXT("The player's input is there to walk before the pause"), Input) || !TestNotNull(TEXT("The dragon is there to throw before the pause"), Dragon)
			|| !TestNotNull(TEXT("The player has an input config"), Player->InputConfig.Get()))
		{
			return false;
		}
		Pause->MoveAction = Player->InputConfig->FindNativeInputAction(BFGameplayTags::InputTag_Move);
		BFSmokeTestLeftover::Hold(*Input, Pause->MoveAction, FInputActionValue(BFSmokeTestLeftover::MoveRight));
		Player->LaunchCharacter(FVector(0.f, 0.f, BFSmokeTestPause::PlayerLaunchSpeed), false, true);
		Dragon->LaunchCharacter(FVector(0.f, 0.f, BFSmokeTestPause::DragonLaunchSpeed), false, true);
		return TestTrue(TEXT("The input config has the move action"), Pause->MoveAction.IsValid());
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the player and the dragon fly up before the pause"), StateTimeout, [Run]()
	{
		const ABFPlayerCharacter* Player = Run->Player.Get();
		const ABFBossCharacter* Dragon = Run->Dragon.Get();
		return Player && Dragon && Player->GetVelocity().Z > BFSmokeTestPause::MovingSpeed && Dragon->GetVelocity().Z > BFSmokeTestPause::MovingSpeed;
	}));
	// The Menu button stays down until the menu is up, so its release reaches the open menu. The menu did not see that press, so the
	// release leaves it open.
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::KeyDown(*this, *Run, BFSmokeTestPause::PauseKey(), false, TEXT("to open")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the pause menu opens, takes the input and focuses its continue button"), StateTimeout, [Run]()
	{
		return BFSmokeTestPause::IsPauseMenuReady(*Run);
	}));
	AddStep(Run, [this, Run, Pause]()
	{
		const bool bOpen = BFSmokeTestPause::CheckOpen(*this, *Run, *Pause, TEXT("Opened with the Menu button"));
		return BFSmokeTestPause::KeyUp(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("that opened the menu")) && bOpen;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("a few frames after the Menu button that opened the menu comes up"), StateTimeout, [Pause]()
	{
		return GFrameCounter >= Pause->Frame + BFSmokeTestPause::RefusedFrames;
	}));
	AddStep(Run, [this, Run]()
	{
		const ABFHUD* HUD = FindHUD(*Run);
		return TestTrue(TEXT("The release of the Menu button that opened the menu leaves it open"), HUD && HUD->IsPauseMenuOpen() && BFSmokeTestPause::IsPauseMenuReady(*Run)
			&& BFSmokeTestPause::IsWorldPaused(*Run));
	});
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The Menu button opens the pause menu, its release included"), TEXT("Open"));
	AddStep(Run, [this, Run, Pause]()
	{
		const bool bFrozen = BFSmokeTestPause::CheckFrozen(*this, *Run, *Pause, TEXT("Under the pause menu"));
		Pause->Frame = GFrameCounter;
		return BFSmokeTestPause::KeyDown(*this, *Run, BFSmokeTestPause::PauseKey(), false, TEXT("to close")) && bFrozen;
	});
	// The Menu button is held a moment, so it repeats, as a pad button or a key held longer than a tap does. The menu closes when the
	// button comes up, so no press of it is left for the game, and the menu does not open again.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("a few frames with the Menu button held down"), StateTimeout, [Pause]()
	{
		return GFrameCounter >= Pause->Frame + BFSmokeTestPause::RefusedFrames;
	}));
	AddStep(Run, [this, Run, Pause]()
	{
		Pause->Frame = GFrameCounter;
		return BFSmokeTestPause::KeyDown(*this, *Run, BFSmokeTestPause::PauseKey(), true, TEXT("held to close"));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("a few frames after the held Menu button repeats"), StateTimeout, [Pause]()
	{
		return GFrameCounter >= Pause->Frame + BFSmokeTestPause::RefusedFrames;
	}));
	AddStep(Run, [this, Run]()
	{
		const ABFHUD* HUD = FindHUD(*Run);
		const bool bOpen = TestTrue(TEXT("The pause menu stays open while the Menu button is held"), HUD && HUD->IsPauseMenuOpen() && BFSmokeTestPause::IsWorldPaused(*Run));
		return BFSmokeTestPause::KeyUp(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("to close")) && bOpen;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the released Menu button closes the pause menu"), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseClosed(*Run); }));
	AddStep(Run, [this, Run, Pause]()
	{
		Pause->Frame = GFrameCounter;
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("a few frames after the Menu button closed the menu"), StateTimeout, [Pause]()
	{
		return GFrameCounter >= Pause->Frame + BFSmokeTestPause::RefusedFrames;
	}));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The Menu button closes the pause menu"), TEXT("Cancel"));
	AddStep(Run, [this, Run, Pause]()
	{
		const bool bClosed = BFSmokeTestPause::CheckClosed(*this, *Run, TEXT("Closed with the Menu button"));
		Pause->WorldSeconds = Run->World.IsValid() ? Run->World->GetTimeSeconds() : 0.0;
		return bClosed;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("world time flows after the pause menu closes"), StateTimeout, [Run, Pause]()
	{
		return Run->World.IsValid() && Run->World->GetTimeSeconds() - Pause->WorldSeconds >= BFSmokeTestPause::FlowSeconds;
	}));
	AddStep(Run, [this, Run, Pause]()
	{
		const ABFBossCharacter* Dragon = Run->Dragon.Get();
		const float DragonMoved = Dragon ? FVector::Dist(Dragon->GetActorLocation(), Pause->DragonLocation) : 0.f;
		const float PlayerMoved = Run->Player.IsValid() ? FVector::Dist(Run->Player->GetActorLocation(), Pause->PlayerLocation) : 0.f;
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pause after close world_passed=%.3f player_moved=%.1f dragon_moved=%.1f"), Run->World->GetTimeSeconds() - Pause->WorldSeconds,
			PlayerMoved, DragonMoved);
		const bool bMoved = TestTrue(FString::Printf(TEXT("The thrown dragon moves again once the menu closes (%.1f cm)"), DragonMoved), DragonMoved > 1.f)
			& TestTrue(FString::Printf(TEXT("The thrown player moves again once the menu closes (%.1f cm)"), PlayerMoved), PlayerMoved > 1.f);
		ABFPlayerCharacter* Player = Run->Player.Get();
		if (UEnhancedInputLocalPlayerSubsystem* Input = Player ? BFSmokeTestLeftover::FindInput(*Player) : nullptr)
		{
			BFSmokeTestLeftover::Release(*Input, Pause->MoveAction);
		}
		return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("to open again")) && bMoved;
	});

	// Q-007, and the review: the controls guide, reached with the down arrow, shows a row for each action of IMC_Player. The
	// gamepad's B takes it back to the menu and the Menu button closes both, also with the focus off them after a click on an empty spot.
	// The menu opens again at once after it closes, while the closed one still leaves the menu layer. The continue button, pressed with
	// Enter, closes it.
	const auto OpenGuide = [this, Run](const TCHAR* When)
	{
		AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, EKeys::Down, TEXT("to the restart button")); });
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the down arrow moves the focus to the restart button"), StateTimeout, [Run]()
		{
			return BFSmokeTestPause::IsPauseMenuReady(*Run, &UBFPauseMenuWidget::GetRestartButton);
		}));
		AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, EKeys::Down, TEXT("to the controls button")); });
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the down arrow moves the focus to the controls button"), StateTimeout, [Run]()
		{
			return BFSmokeTestPause::IsPauseMenuReady(*Run, &UBFPauseMenuWidget::GetControlsButton);
		}));
		BFSmokeTestMenu::AddSoundCheck(*this, Run, FString::Printf(TEXT("The arrows go to the controls button (%s)"), When), TEXT("Move Move"));
		AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, EKeys::Enter, TEXT("on the controls button")); });
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, FString::Printf(TEXT("the controls guide opens over the pause menu and focuses its back button (%s)"), When), StateTimeout, [Run]()
		{
			UBFControlsGuideWidget* Guide = BFSmokeTestPause::FindControlsGuide(*Run);
			return Guide && Guide->IsActivated() && BFSmokeTestPause::TopMenu(*Run) == Guide && InputModeName(*Run) == TEXT("Menu")
				&& HasFocus(Guide->GetBackButton(), FindController(*Run)) && MenuCount(*Run) == 2;
		}));
		BFSmokeTestMenu::AddSoundCheck(*this, Run, FString::Printf(TEXT("The controls guide opens (%s)"), When), TEXT("Confirm"));
	};
	// The pad's buttons work while the focus is off the menu. The menu takes a lost focus back on the next frame (Q-022), so the button comes
	// in the frame the focus leaves. A pad press after the mouse switches CommonUI to the pad, and the switch gives the menu the focus, so a
	// pad button with no use in the menu comes first.
	const auto PressWithFocusOff = [this, Run](const TCHAR* When, const FKey& Key, TFunction<const UWidget*(const FRun&)> GetMenu)
	{
		AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::UnusedPadKey(), TEXT("to switch to the pad")); });
		BFSmokeTestMenu::Settle(*this, Run, FString::Printf(TEXT("the pad takes over from the mouse (%s)"), When));
		AddStep(Run, [this, Run, When, Key, GetMenu]()
		{
			const bool bOn = TestTrue(FString::Printf(TEXT("%s: the menu has the focus before it leaves"), When), HasFocus(GetMenu(*Run), FindController(*Run)));
			BFSmokeTestMenu::FocusViewport(*Run);
			const bool bOff = TestFalse(FString::Printf(TEXT("%s: the focus is off the menu before the pad button"), When), HasFocus(GetMenu(*Run), FindController(*Run)));
			const bool bPad = TestTrue(FString::Printf(TEXT("%s: the pad is the input"), When), BFSmokeTestPause::IsUsingPad(*Run));
			return BFSmokeTestPause::Press(*this, *Run, Key, When) && bOn && bOff && bPad;
		});
	};
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the pause menu opens again"), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseMenuReady(*Run); }));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The pause menu opens again"), TEXT("Open"));
	BFSmokeTestMenu::AddRules(*this, Run, { TEXT("On the pause menu"), [Run]() -> UUserWidget* { return BFSmokeTestPause::FindPauseMenu(*Run); },
		[Run]() { return BFSmokeTestPause::FindPauseMenu(*Run)->GetContinueButton(); }, [Run]() { return BFSmokeTestPause::FindPauseMenu(*Run)->GetRestartButton(); },
		EKeys::Down, EKeys::Up, EKeys::Gamepad_DPad_Up });
	OpenGuide(TEXT("first"));
	AddStep(Run, [this, Run]()
	{
		TestEqual(TEXT("Menus on the menu layer under the controls guide"), MenuCount(*Run), 2);
		return BFSmokeTestPause::CheckControlsGuide(*this, *Run);
	});
	AddStep(Run, [this, Run]()
	{
		const UBFControlsGuideWidget* Guide = BFSmokeTestPause::FindControlsGuide(*Run);
		return BFSmokeTestMenu::CheckSelected(*this, *Run, Guide, Guide ? Guide->GetBackButton() : nullptr, TEXT("On the controls guide"));
	});
	PressWithFocusOff(TEXT("To leave the controls guide"), BFSmokeTestPause::BackKey(), [](const FRun& R) -> const UWidget* { return BFSmokeTestPause::FindControlsGuide(R); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("B takes the controls guide back to the pause menu"), StateTimeout, [Run]()
	{
		return BFSmokeTestPause::IsPauseMenuReady(*Run) && MenuCount(*Run) == 1;
	}));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("B steps back from the controls guide"), TEXT("Cancel"));
	AddStep(Run, [this, Run]() { return TestTrue(TEXT("The world is still paused back on the pause menu"), BFSmokeTestPause::IsWorldPaused(*Run)); });
	OpenGuide(TEXT("for its back button"));
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, EKeys::Enter, TEXT("on the back button")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the back button takes the controls guide back to the pause menu"), StateTimeout, [Run]()
	{
		return BFSmokeTestPause::IsPauseMenuReady(*Run) && MenuCount(*Run) == 1;
	}));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The back button chosen with Enter"), TEXT("Cancel"));
	OpenGuide(TEXT("again"));
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("to close the controls guide and the menu")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the Menu button closes the controls guide and the pause menu"), StateTimeout, [Run]()
	{
		return BFSmokeTestPause::IsPauseClosed(*Run);
	}));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The Menu button closes the controls guide and the pause menu"), TEXT("Cancel"));
	AddStep(Run, [this, Run]()
	{
		const bool bClosed = BFSmokeTestPause::CheckClosed(*this, *Run, TEXT("Closed from the controls guide with the Menu button"));
		return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("to open before closing it at once")) && bClosed;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the pause menu opens to be closed at once"), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseMenuReady(*Run); }));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The pause menu opens to be closed at once"), TEXT("Open"));
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("to close before opening at once")); });
	// The world runs and the game has the input, while the closed menu is still on the menu layer.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the game has the input again after the Menu button closed the menu"), StateTimeout, [Run]()
	{
		return !BFSmokeTestPause::IsWorldPaused(*Run) && InputModeName(*Run) == TEXT("Game");
	}));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The Menu button closes the pause menu at once"), TEXT("Cancel"));
	AddStep(Run, [this, Run]()
	{
		const ABFHUD* HUD = FindHUD(*Run);
		const UBFMenuLayer* Layer = HUD ? HUD->GetMenuLayer() : nullptr;
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pause reopen menus=%d active=%d"), MenuCount(*Run), Layer ? Layer->GetActiveMenuCount() : -1);
		const bool bLeaving = TestTrue(FString::Printf(TEXT("The closed menu still leaves the menu layer when the Menu button opens it again (%d menus)"), MenuCount(*Run)),
			MenuCount(*Run) >= 1);
		return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("to open at once after closing")) && bLeaving;
	});
	// While the new menu waits for the closed one to leave, it is not active yet, and the HUD must not push another.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the Menu button pauses the world again right after the close"), StateTimeout, [Run]()
	{
		return BFSmokeTestPause::IsWorldPaused(*Run);
	}));
	AddStep(Run, [this, Run]()
	{
		ABFHUD* HUD = FindHUD(*Run);
		const UBFMenuLayer* Layer = HUD ? HUD->GetMenuLayer() : nullptr;
		if (!TestNotNull(TEXT("The HUD and its menu layer are there while the menu waits"), Layer))
		{
			return false;
		}
		const int32 Menus = MenuCount(*Run);
		const int32 Active = Layer->GetActiveMenuCount();
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pause waiting menus=%d active=%d paused=%d input=%s"), Menus, Active, BFSmokeTestPause::IsWorldPaused(*Run) ? 1 : 0, *InputModeName(*Run));
		const bool bWaiting = TestEqual(TEXT("The menu opened at once waits, not yet active, behind the closed one"), Active, 0);
		const bool bRefused = TestFalse(TEXT("The HUD does not open a second pause menu while the first waits"), HUD->TryOpenPauseMenu());
		const bool bOne = TestEqual(TEXT("Menus on the menu layer after the refused second open"), MenuCount(*Run), Menus);
		return bWaiting && bRefused && bOne;
	});
	// The world stands at once. The stack shows the new menu once the closed one has left, and the viewport lets go of the mouse a frame
	// after the menu takes the input.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the pause menu opens again at once after it closed"), StateTimeout, [Run]()
	{
		const UCommonUIActionRouterBase* Router = FindRouter(*Run);
		return BFSmokeTestPause::IsPauseMenuReady(*Run) && MenuCount(*Run) == 1 && Router && !Router->CanProcessNormalGameInput();
	}));
	AddStep(Run, [this, Run, Pause]() { return BFSmokeTestPause::CheckOpen(*this, *Run, *Pause, TEXT("Opened at once after closing")); });
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The pause menu opens at once after it closed"), TEXT("Open"));
	PressWithFocusOff(TEXT("To close with the focus off the menu"), BFSmokeTestPause::PauseKey(), [](const FRun& R) -> const UWidget* { return BFSmokeTestPause::FindPauseMenu(R); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the Menu button closes the pause menu with the focus off it"), StateTimeout, [Run]()
	{
		return BFSmokeTestPause::IsPauseClosed(*Run);
	}));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The Menu button closes the pause menu with the focus off it"), TEXT("Cancel"));
	AddStep(Run, [this, Run]()
	{
		const bool bClosed = BFSmokeTestPause::CheckClosed(*this, *Run, TEXT("Closed with the Menu button with the focus off the menu"));
		return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("to open for the continue button")) && bClosed;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the pause menu opens for the continue button"), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseMenuReady(*Run); }));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The pause menu opens for the continue button"), TEXT("Open"));
	// Q-027: the look stays through the pause menu closed with a key, opened with the pad. Enter switches the input from the pad to the
	// keyboard.
	TSharedRef<BFSmokeTestPadSwitch::FState> EnterLook = MakeShared<BFSmokeTestPadSwitch::FState>();
	AddStep(Run, [this, Run, EnterLook]()
	{
		BFSmokeTestPadSwitch::Remember(*Run, *EnterLook);
		return BFSmokeTestPause::Press(*this, *Run, EKeys::Enter, TEXT("on the continue button"));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the continue button closes the pause menu"), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseClosed(*Run); }));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The continue button chosen with Enter"), TEXT("Confirm"));
	BFSmokeTestPadSwitch::AddSettle(*this, Run, EnterLook, TEXT("Enter closed the pause menu"));
	AddStep(Run, [this, Run, EnterLook]()
	{
		const bool bLook = BFSmokeTestPadSwitch::CheckLookStays(*this, *Run, *EnterLook, TEXT("The pause menu closed with Enter"), false);
		return BFSmokeTestPause::CheckClosed(*this, *Run, TEXT("Closed with the continue button")) && bLook;
	});
	// Q-022: the pad's A and a left click choose the button as Enter does, and the closed menu takes no focus back.
	// A press and its release come a few frames apart, as a player's do: the pad's A needs the button hovered at the release.
	const auto ChooseContinue = [this, Run](const TCHAR* What, TFunction<void(bool bDown)> Choose, const TCHAR* DownSounds = TEXT(""))
	{
		TSharedRef<BFSmokeTestPadSwitch::FState> Look = MakeShared<BFSmokeTestPadSwitch::FState>();
		AddStep(Run, [this, Run, Look]()
		{
			BFSmokeTestPadSwitch::Remember(*Run, *Look);
			// After the keyboard or the mouse the Menu button switches CommonInput to the pad from the platform cursor, as in the game.
			if (!BFSmokeTestPause::IsUsingPad(*Run))
			{
				BFSmokeTestPadSwitch::HandCursorToCommonUI();
			}
			return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("to open for another way to choose"));
		});
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, FString::Printf(TEXT("the pause menu opens for %s"), What), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseMenuReady(*Run); }));
		// The pad's A is a click where the cursor is, on the focused button. The menu layer lets no click through while the menu fades in.
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, FString::Printf(TEXT("the pause menu takes a click for %s"), What), StateTimeout, [Run]()
		{
			const UBFPauseMenuWidget* Menu = BFSmokeTestPause::FindPauseMenu(*Run);
			return Menu && BFSmokeTestMenu::IsClickable(*Menu->GetContinueButton());
		}));
		BFSmokeTestMenu::AddSoundCheck(*this, Run, FString::Printf(TEXT("The pause menu opens for %s"), What), TEXT("Open"));
		// CommonUI moves the pad's cursor onto the focused button a frame after the focus. A long frame ends the fade before that.
		BFSmokeTestMenu::Settle(*this, Run, FString::Printf(TEXT("the pause menu took a click for %s"), What));
		AddStep(Run, [Choose]() { Choose(true); return true; });
		BFSmokeTestMenu::Settle(*this, Run, FString::Printf(TEXT("%s went down"), What));
		BFSmokeTestMenu::AddSoundCheck(*this, Run, FString::Printf(TEXT("%s went down"), What), DownSounds);
		AddStep(Run, [Choose]() { Choose(false); return true; });
		// The closed menu fades out on the menu layer for a while. The focus moves in that time, and the menu has to leave it alone.
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, FString::Printf(TEXT("%s on the continue button gives the input back to the game"), What), StateTimeout, [Run]()
		{
			return !BFSmokeTestPause::IsWorldPaused(*Run) && InputModeName(*Run) == TEXT("Game");
		}));
		const auto CheckViewportFocus = [this, Run, What](const TCHAR* When)
		{
			const TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetUserFocusedWidget(FindController(*Run)->GetLocalPlayer()->GetSlateUser()->GetUserIndex());
			return TestTrue(FString::Printf(TEXT("After %s chose continue the viewport keeps the focus while the menu %s (%s)"), What, When, Focused ? *Focused->ToString() : TEXT("none")),
				Focused && Focused == Run->World->GetGameViewport()->GetGameViewportWidget());
		};
		AddStep(Run, [this, Run, What]()
		{
			BFSmokeTestMenu::FocusViewport(*Run);
			return TestTrue(FString::Printf(TEXT("After %s chose continue the menu still fades out"), What), MenuCount(*Run) >= 1);
		});
		BFSmokeTestMenu::Settle(*this, Run, FString::Printf(TEXT("%s chose continue"), What));
		AddStep(Run, [CheckViewportFocus]() { return CheckViewportFocus(TEXT("fades out")); });
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, FString::Printf(TEXT("%s on the continue button closes the pause menu"), What), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseClosed(*Run); }));
		AddStep(Run, [this, Run, What, CheckViewportFocus, Look]()
		{
			const bool bLook = BFSmokeTestPadSwitch::CheckLookStays(*this, *Run, *Look, *FString::Printf(TEXT("The pause menu closed with %s"), What));
			return BFSmokeTestPause::CheckClosed(*this, *Run, What) && CheckViewportFocus(TEXT("is gone")) && bLook;
		});
		BFSmokeTestMenu::AddSoundCheck(*this, Run, FString::Printf(TEXT("%s chose continue"), What), TEXT("Confirm"));
	};
	const auto HoldKey = [this, Run](const FKey& Key) -> TFunction<void(bool)>
	{
		return [this, Run, Key](bool bDown)
		{
			bDown ? BFSmokeTestPause::KeyDown(*this, *Run, Key, false, TEXT("on the continue button")) : BFSmokeTestPause::KeyUp(*this, *Run, Key, TEXT("on the continue button"));
		};
	};
	ChooseContinue(TEXT("The pad's A"), HoldKey(EKeys::Gamepad_FaceButton_Bottom));
	// The cursor rests on the continue button while the arrow leaves it. The click selects and chooses it, and sounds once.
	ChooseContinue(TEXT("A left click on the button that is not selected"), [this, Run](bool bDown)
	{
		if (bDown)
		{
			const UBFPauseMenuWidget* Menu = BFSmokeTestPause::FindPauseMenu(*Run);
			BFSmokeTestMenu::MoveMouse(*Run, BFSmokeTestMenu::SpotOn(*Menu->GetContinueButton()));
			PressKey(*FindController(*Run), EKeys::Down);
			TestTrue(TEXT("The arrow leaves the continue button under the cursor"), HasFocus(Menu->GetRestartButton(), FindController(*Run)));
		}
		BFSmokeTestMenu::PressMouse(*Run, EKeys::LeftMouseButton, bDown);
	}, TEXT("Move"));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the thrown player and dragon land"), StateTimeout, [Run]()
	{
		const ABFPlayerCharacter* Player = Run->Player.Get();
		const ABFBossCharacter* Dragon = Run->Dragon.Get();
		return Player && Dragon && Player->GetCharacterMovement()->IsMovingOnGround() && Dragon->GetCharacterMovement()->IsMovingOnGround();
	}));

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
		Run->ResultSounds.Reset();
		Run->DissolveWatch = {};
		Run->DissolveWatch.DiedAt = Run->World->GetTimeSeconds();
		GEngine->Exec(Run->World.Get(), TEXT("bf.Cheat.KillPlayer"));
		return TestEqual(TEXT("The player's HP after bf.Cheat.KillPlayer"), HP(*PlayerASC), 0.f);
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the player is dead"), DeathTimeout, [Run]()
	{
		const ABFPlayerCharacter* Player = Run->Player.Get();
		return Player && Player->GetAbilitySystemComponent()->HasMatchingGameplayTag(BFGameplayTags::State_Dead);
	}));
	BFSmokeTestResultSound::AddCheck(*this, Run, TEXT("The death, before its banner"), {});
	// Q-007: the Menu button does nothing from the frame the player is dead.
	AddStep(Run, [this, Run]()
	{
		const bool bRefused = BFSmokeTestPause::CheckRefused(*this, *Run, 0, TEXT("Right after the death"));
		return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("right after the death")) && bRefused;
	});
	// The damage wakes the dragon, so the retry has to put it back to sleep.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the hurt dragon wakes into Awaken"), StateTimeout, [Run]() { return IsDragonIn(*Run, AwakenState); }));

	// Q-005: the death banner comes on screen, then leaves it on its own, with no retry before the menu.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the death banner is on screen"), StateTimeout, [Run]()
	{
		return IsDeathBannerOnScreen(*Run) && RetryCount(*Run) == 0;
	}));
	AddStep(Run, [this, Run]() { return CheckBannerShowsSettings(*this, *Run, false); });
	// Q-024: the banner's sound comes with the banner, once, and not at the death.
	BFSmokeTestResultSound::AddCheck(*this, Run, TEXT("The death banner comes on screen"), { BFSmokeTestResultSound::PlayDeath });
	BFSmokeTestResultSound::AddWaitForSound(*this, Run, TEXT("under the death banner"), BFSmokeTestResultSound::DeathSound);
	// Q-007: the Menu button does nothing during the death sequence.
	AddStep(Run, [this, Run, Pause]()
	{
		Pause->Frame = GFrameCounter;
		return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("during the death sequence"));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("a few frames after the Menu button in the death sequence"), StateTimeout, [Pause]()
	{
		return GFrameCounter >= Pause->Frame + BFSmokeTestPause::RefusedFrames;
	}));
	// The rest of the banner runs fast. It is not cut short, for the menu has to find the body gone.
	AddStep(Run, [this, Run]()
	{
		const bool bRefused = BFSmokeTestPause::CheckRefused(*this, *Run, 0, TEXT("During the death sequence"));
		Run->World->GetWorldSettings()->SetTimeDilation(BannerTimeDilation);
		return bRefused;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the death banner leaves the screen"), RetryTimeout, [Run]()
	{
		if (WatchBanner(*Run) && RetryCount(*Run) == 0)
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
		Run->World->GetWorldSettings()->SetTimeDilation(1.f);
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke death banner ended retries=%d on_its_own=%d death_to_end=%.2f"), Run->RetriesWhenDeathBannerEnded,
			Run->bDeathBannerEndedOnItsOwn ? 1 : 0, FPlatformTime::Seconds() - Run->KilledAt);
		const bool bBeforeRetry = TestEqual(TEXT("The death banner leaves the screen before the retry"), Run->RetriesWhenDeathBannerEnded, 0);
		const bool bOnItsOwn = TestTrue(TEXT("The death banner ran to its end (it was not cut off)"), Run->bDeathBannerEndedOnItsOwn);
		return bBeforeRetry && bOnItsOwn;
	});

	// Q-025: the result menu opens as after a victory, and its restart button starts the retry, once.
	const TSharedRef<BFSmokeTestDeathMenu::FState> FirstDeathMenu = BFSmokeTestDeathMenu::AddOpens(*this, Run, TEXT("The first death"), true);
	BFSmokeTestDeathMenu::AddRestart(*this, Run, FirstDeathMenu, TEXT("The first death"));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the retry starts"), RetryTimeout, [Run]()
	{
		const UWorld* World = Run->World.Get();
		const UBFFightFlowSubsystem* Flow = World ? World->GetSubsystem<UBFFightFlowSubsystem>() : nullptr;
		return Flow && Flow->GetRetryCount() > 0;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the dragon sleeps in Dormant after the retry"), StateTimeout, [Run]() { return IsDragonIn(*Run, DormantState); }));
	AddStep(Run, [this, Run]() { return CheckRunReset(*this, *Run, 1); });
	// Q-024: the death still sounds as it did. The retry fades out what is left of the banner's sound, looked at below.
	AddStep(Run, [this, Run]()
	{
		for (const FName Sound : BFSmokeTestResultSound::PlayerDeathSounds)
		{
			const double Seconds = BFSmokeTestResultSound::LastHeardAt(*Run, Sound) - Run->KilledAt;
			UE_LOG(LogBossFight, Log, TEXT("BFSmoke %s last heard %.3f s after the death"), *Sound.ToString(), Seconds);
			TestTrue(FString::Printf(TEXT("%s still plays at the death"), *Sound.ToString()), Seconds > 0.0);
		}
		return true;
	});
	BFSmokeTestResultSound::AddCheck(*this, Run, TEXT("The retry after the death"), { BFSmokeTestResultSound::FadeDeath() });

	// Q-012: nothing from before the death is on the player, and the keys held through the death do nothing.
	AddStep(Run, [this, Run, Leftover]()
	{
		BFSmokeTestLeftover::StartClean(*Run, *Leftover);
		return BFSmokeTestLeftover::ExpectClean(*this, *Run, *Leftover, TEXT("Right after the retry"));
	});
	BFSmokeTestLeftover::AddWaitWhileClean(*this, Run, Leftover, TEXT("after the retry"));
	// Q-012: a moment later the run still stands where the retry left it, with the keys still held.
	AddStep(Run, [this, Run, Leftover]()
	{
		const ABFPlayerCharacter* Player = Run->Player.Get();
		const UWorld* World = Run->World.Get();
		const UBFFightFlowSubsystem* Flow = World ? World->GetSubsystem<UBFFightFlowSubsystem>() : nullptr;
		if (!TestNotNull(TEXT("A moment after the retry: the player is there"), Player))
		{
			return false;
		}
		TestFalse(TEXT("A moment after the retry: the player is alive (no State.Dead)"), Player->GetAbilitySystemComponent()->HasMatchingGameplayTag(BFGameplayTags::State_Dead));
		TestEqual(TEXT("A moment after the retry: retry count"), Flow ? Flow->GetRetryCount() : -1, 1);
		TestTrue(FString::Printf(TEXT("A moment after the retry: the dragon sleeps in Dormant (in %s)"), *DragonStates(*Run)), IsDragonIn(*Run, DormantState));
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke a moment after retry world_seconds=%.3f retries=%d dragon_states=%s"), World ? World->GetTimeSeconds() - Leftover->CleanSince : -1.0,
			Flow ? Flow->GetRetryCount() : -1, *DragonStates(*Run));
		return BFSmokeTestLeftover::ExpectClean(*this, *Run, *Leftover, TEXT("A moment after the retry"));
	});
	BFSmokeTestResultSound::AddFadeCheck(*this, Run, TEXT("The retry after the death"), BFSmokeTestResultSound::DeathSound);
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

	// Q-005: the run moves off its start again and the dragon dies. The victory banner comes on screen and leaves it, then the result menu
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
		// The asset's blackout, so that the presses fall in it on a slow frame too.
		if (UBFResultSettings* Short = ShortenResults(*this, *Run))
		{
			Short->BlackoutSeconds = ResultSettingsAsset().BlackoutSeconds;
		}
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
	BFSmokeTestResultSound::AddCheck(*this, Run, TEXT("The killing blow, before the victory banner"), {});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the victory banner is on screen"), VictoryBannerTimeout, [Run]()
	{
		return IsVictoryBannerOnScreen(*Run);
	}));
	AddStep(Run, [this, Run]() { return CheckBannerShowsSettings(*this, *Run, true); });
	BFSmokeTestResultSound::AddCheck(*this, Run, TEXT("The victory banner comes on screen"), { BFSmokeTestResultSound::PlayVictory });
	BFSmokeTestResultSound::AddWaitForSound(*this, Run, TEXT("under the victory banner"), BFSmokeTestResultSound::VictorySound);
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The death and the victory, with the Menu button refused"), TEXT(""));
	// Q-021 review: the pause opens in the frame the result menu opens. The result menu closes it and opens as usual, and the fight HUD the
	// pause hid comes back after the retry.
	TSharedRef<FResultMenuEarlyInput> EarlyInput = MakeShared<FResultMenuEarlyInput>();
	AddStep(Run, [Run, EarlyInput]()
	{
		StartPauseRace(Run, EarlyInput);
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the victory banner leaves the screen"), StateTimeout, [Run]()
	{
		return !WatchBanner(*Run);
	}));
	// The blackout starts when the HUD opens the menu. The menu widget is active at once, or after the stack's transition from the pause
	// menu the race opened.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the result menu opens"), StateTimeout, [Run]()
	{
		const ABFHUD* HUD = FindHUD(*Run);
		if (!HUD || !HUD->GetResultMenu() || !HUD->GetResultMenu()->IsOpen())
		{
			return false;
		}
		Run->BlackoutWhenMenuOpened = HUD->GetResultMenu()->GetBlackoutOpacity();
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the result menu is active"), StateTimeout, [Run]()
	{
		const UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		return Menu && Menu->IsActivated();
	}));
	AddStep(Run, [this, Run, EarlyInput]()
	{
		EarlyInput->StopPauseRace();
		const ABFHUD* HUD = FindHUD(*Run);
		const UBFResultMenuViewModel* ViewModel = HUD ? HUD->GetResultMenu() : nullptr;
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke after the pause race frame=%llu opened=%d pause_open=%d paused=%d menus=%d elapsed=%.3f"), EarlyInput->PauseRaceFrame,
			EarlyInput->bPauseRaceOpened ? 1 : 0, HUD && HUD->IsPauseMenuOpen() ? 1 : 0, BFSmokeTestPause::IsWorldPaused(*Run) ? 1 : 0, MenuCount(*Run),
			ViewModel ? ViewModel->GetElapsedSeconds() : -1.f);
		bool bOk = TestTrue(TEXT("The pause race opened the pause menu in the frame the result menu opens"), EarlyInput->bPauseRaceOpened);
		bOk &= TestFalse(TEXT("After the pause race: the result menu closed the pause menu"), HUD && HUD->IsPauseMenuOpen());
		bOk &= TestFalse(TEXT("After the pause race: the world is not paused"), BFSmokeTestPause::IsWorldPaused(*Run));
		return bOk;
	});
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The pause menu that opens in the frame the result menu opens"), TEXT("Open"));
	// Q-021 review: in the blackout the d-pad and Enter choose nothing and move no focus.
	AddStep(Run, [this, Run, EarlyInput]()
	{
		const ABFHUD* HUD = FindHUD(*Run);
		const UBFResultMenuViewModel* ViewModel = HUD ? HUD->GetResultMenu() : nullptr;
		const UBFResultSettings* Settings = HUD ? HUD->ResultSettings.Get() : nullptr;
		APlayerController* Controller = FindController(*Run);
		if (!TestNotNull(TEXT("The fight has a player controller for the presses in the blackout"), Controller) || !TestNotNull(TEXT("The HUD has the result settings"), Settings)
			|| !WatchResultButtons(*this, *Run, EarlyInput))
		{
			return false;
		}
		bool bOk = TestTrue(TEXT("The presses fall in the blackout"), ViewModel && ViewModel->GetElapsedSeconds() < Settings->BlackoutSeconds);
		bOk &= CheckResultMenuWaits(*this, *Run, TEXT("In the blackout"));
		PressKey(*Controller, EKeys::Gamepad_DPad_Right);
		PressKey(*Controller, EKeys::Enter);
		PressKey(*Controller, EKeys::Gamepad_FaceButton_Bottom);
		bOk &= CheckResultMenuWaits(*this, *Run, TEXT("After the presses in the blackout"));
		return bOk;
	});
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("In the blackout, with its presses"), TEXT(""));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the result menu's band starts to fade in"), StateTimeout, [Run]() { return IsResultBandComing(*Run); }));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The result menu's band starts to fade in"), TEXT("Open"));
	// The action router applies the menu's input config on its own tick after the push, and the menu gives its retry button the focus once
	// the band is fully shown.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the result menu takes the input and focuses its retry button"), StateTimeout, [Run]()
	{
		UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		UBFTextButton* RetryButton = Menu ? Menu->GetRetryButton() : nullptr;
		APlayerController* Controller = FindController(*Run);
		return RetryButton && InputModeName(*Run) == TEXT("Menu") && (RetryButton->HasUserFocus(Controller) || RetryButton->HasUserFocusedDescendants(Controller));
	}));
	// Q-021: the screen goes black, then the band with the prompt and the two buttons shows.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the result menu's band shows after the blackout"), StateTimeout, [Run]() { return IsResultPromptShown(*Run); }));
	AddStep(Run, [this, Run]() { return CheckResultMenuScreen(*this, *Run, TEXT("After the first victory")); });
	AddStep(Run, [this, Run, EarlyInput]()
	{
		const UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		const bool bIgnored = CheckResultMenuIgnoredEarlyInput(*this, *Run, *EarlyInput, TEXT("After the first victory"));
		const bool bRetry = TestTrue(TEXT("After the first victory: the d-pad before the band moved no focus, the retry button has it"),
			Menu && HasFocus(Menu->GetRetryButton(), FindController(*Run)) && !HasFocus(Menu->GetTitleButton(), FindController(*Run)));
		return bIgnored && bRetry;
	});
	// Q-007: the Menu button does nothing while the result menu is open.
	AddStep(Run, [this, Run, Pause]()
	{
		Pause->Frame = GFrameCounter;
		return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("on the result menu"));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("a few frames after the Menu button on the result menu"), StateTimeout, [Pause]()
	{
		return GFrameCounter >= Pause->Frame + BFSmokeTestPause::RefusedFrames;
	}));
	AddStep(Run, [this, Run]()
	{
		const bool bRefused = BFSmokeTestPause::CheckRefused(*this, *Run, 1, TEXT("On the result menu"));
		const UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		const bool bTop = TestTrue(TEXT("On the result menu: the result menu is still the top menu"), Menu && Menu->IsActivated());
		const bool bFocus = TestTrue(TEXT("On the result menu: the retry button keeps the focus"), Menu && HasFocus(Menu->GetRetryButton(), FindController(*Run)));
		return bRefused && bTop && bFocus;
	});
	// Q-027: the switch from the keyboard to the pad on the result menu. The menu does not capture the cursor, so the move of the new
	// stand-in cursor reaches no captor.
	TSharedRef<BFSmokeTestPadSwitch::FState> ResultSwitch = MakeShared<BFSmokeTestPadSwitch::FState>();
	AddStep(Run, [this, Run]()
	{
		const APlayerController* Controller = FindController(*Run);
		if (!TestNotNull(TEXT("A player controller is there to use the keyboard on the result menu"), Controller))
		{
			return false;
		}
		const int32 SlateUser = Controller->GetLocalPlayer()->GetSlateUser()->GetUserIndex();
		FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(EKeys::ScrollLock, FModifierKeysState(), SlateUser, false, 0, 0));
		FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(EKeys::ScrollLock, FModifierKeysState(), SlateUser, false, 0, 0));
		PinCursor();
		return true;
	});
	AddStep(Run, [this, Run, ResultSwitch]() { return BFSmokeTestPadSwitch::SwitchToPad(*this, *Run, *ResultSwitch, TEXT("on the result menu")); });
	BFSmokeTestPadSwitch::AddSettle(*this, Run, ResultSwitch, TEXT("the switch to the pad on the result menu"));
	AddStep(Run, [this, Run, ResultSwitch]()
	{
		const ABFPlayerCharacter* Player = Run->Player.Get();
		const bool bLock = TestTrue(TEXT("The switch to the pad on the result menu: the player is still locked on"), Player && Player->GetLockOn()->IsLockedOn());
		return BFSmokeTestPadSwitch::CheckLookStays(*this, *Run, *ResultSwitch, TEXT("The switch to the pad on the result menu"), true) && bLock;
	});
	// Presses the menu's retry button the way a player does: an Accept key (Enter) to the button that has the keyboard focus.
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The first selection and the Menu button on the result menu"), TEXT(""));
	AddStep(Run, [this, Run]()
	{
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke banner watch victory looks=%d menus=%d"), Run->BannerWatch.Looks, Run->BannerWatch.Menus);
		TestEqual(TEXT("No menu is open while the victory banner is on screen or as it ends"), Run->BannerWatch.Menus, 0);
		Run->BannerWatch = {};
		UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		UBFTextButton* RetryButton = Menu ? Menu->GetRetryButton() : nullptr;
		if (!TestNotNull(TEXT("The result menu has its retry button"), RetryButton))
		{
			return false;
		}
		TestEqual(TEXT("Menus open on the menu layer"), MenuCount(*Run), 1);
		TestTrue(TEXT("The result menu is in the viewport"), Menu->IsVisible() && Menu->GetCachedWidget().IsValid());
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
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The restart button of the result menu chosen"), TEXT("Confirm"));
	BFSmokeTestResultSound::AddCheck(*this, Run, TEXT("The restart from the result menu"), { BFSmokeTestResultSound::FadeVictory() });
	// Q-005: the same reset as the retry after a death, the menu is closed, the input is back with the game, and the map was not opened again.
	AddStep(Run, [this, Run]()
	{
		const bool bReset = CheckRunReset(*this, *Run, 2);
		const bool bGone = CheckResultMenuGone(*this, *Run, TEXT("After the retry from the result menu"));
		const UCommonUIActionRouterBase* Router = FindRouter(*Run);
		TestEqual(TEXT("No menu is open after the retry"), MenuCount(*Run), 0);
		TestFalse(TEXT("The banner is off screen after the retry"), IsBannerOnScreen(*Run));
		TestEqual(TEXT("The input is back with the game"), InputModeName(*Run), FString(TEXT("Game")));
		TestTrue(TEXT("The game takes input again"), Router && Router->CanProcessNormalGameInput());
		const UBFFightFlowSubsystem* Flow = FindFlow(*Run);
		TestFalse(TEXT("The fight flow no longer counts the boss as defeated"), Flow && Flow->IsBossDefeated());
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke after menu retry retries=%d menus=%d input=%s kill_to_check=%.2f"), RetryCount(*Run), MenuCount(*Run), *InputModeName(*Run),
			FPlatformTime::Seconds() - Run->DragonKilledAt);
		return bReset && bGone;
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

	// Q-007: the pause menu's restart button gives the retry's reset. The run is left as dirty as at the death (Q-012): off its start,
	// sprinting and guarding on held pad buttons, locked on, mid-attack with a press buffered, under a long effect, the dragon moved off
	// its start. The menu opens in that state, and the restart, reached with the down arrow and pressed with Enter, puts the run back.
	// As after a death, the buttons held through it do nothing until pressed again (Q-007 review). The light attack button goes down
	// with the Menu button and comes up under the menu: a button let go of under the menu works on its first press after the restart.
	TSharedRef<BFSmokeTestLeftover::FState> PauseLeftover = MakeShared<BFSmokeTestLeftover::FState>();
	TSharedRef<FKey> PauseAttackKey = MakeShared<FKey>();
	TSharedRef<uint64> PadFrame = MakeShared<uint64>(0);
	// Q-027: the result menu was last worked with the mouse, so the first pad button switches CommonInput to the pad. Before the fix that
	// switch turned the control rotation from P=0 Y=0 to P=40 Y=128, in this test and in the packaged game. The switch gives the cursor
	// user a new stand-in cursor at the lowest int32 and moves it to the focused widget, a move beyond any mouse, while the game viewport
	// has the capture (BFCursorMoveRules). The look stays through the switch, through the pause menu opened and closed with the pad after
	// the mouse, free and locked on, and through the keyboard's pause; the mouse and the stick turn the look after it as before. The setup
	// below turns the player after the last switch.
	TSharedRef<BFSmokeTestPadSwitch::FState> PadSwitch = MakeShared<BFSmokeTestPadSwitch::FState>();
	AddStep(Run, [this, Run, PadSwitch]() { return BFSmokeTestPadSwitch::SwitchToPad(*this, *Run, *PadSwitch, TEXT("after the result menu")); });
	BFSmokeTestPadSwitch::AddSettle(*this, Run, PadSwitch, TEXT("the switch to the pad after the result menu"));
	AddStep(Run, [this, Run, PadSwitch]()
	{
		const bool bLook = BFSmokeTestPadSwitch::CheckLookStays(*this, *Run, *PadSwitch, TEXT("The switch to the pad after the result menu"), true);
		return BFSmokeTestPadSwitch::MoveMouse(*this, *Run, *PadSwitch, TEXT("before the pause")) && bLook;
	});
	BFSmokeTestPadSwitch::AddSettle(*this, Run, PadSwitch, TEXT("the mouse move before the pause"));
	AddStep(Run, [this, Run, PadSwitch]()
	{
		const bool bMouse = BFSmokeTestPadSwitch::CheckMouseTurns(*this, *Run, *PadSwitch, TEXT("Before the pause"));
		BFSmokeTestPadSwitch::Remember(*Run, *PadSwitch);
		BFSmokeTestPadSwitch::HandCursorToCommonUI();
		return BFSmokeTestPause::KeyDown(*this, *Run, BFSmokeTestPause::PauseKey(), false, TEXT("to open after the mouse")) && bMouse;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the Menu button opens the pause menu after the mouse"), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseMenuReady(*Run); }));
	AddStep(Run, [this, Run, PadSwitch]()
	{
		const bool bLook = BFSmokeTestPadSwitch::CheckLookStays(*this, *Run, *PadSwitch, TEXT("The pause menu opened with the pad after the mouse"), true);
		return BFSmokeTestPause::KeyUp(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("that opened the menu after the mouse")) && bLook;
	});
	BFSmokeTestPadSwitch::AddSettle(*this, Run, PadSwitch, TEXT("the Menu button that opened the menu after the mouse comes up"));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The Menu button opens the pause menu after the mouse"), TEXT("Open"));
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::KeyDown(*this, *Run, BFSmokeTestPause::PauseKey(), false, TEXT("to close after the mouse")); });
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::KeyUp(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("to close after the mouse")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the Menu button closes the pause menu opened after the mouse"), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseClosed(*Run); }));
	BFSmokeTestPadSwitch::AddSettle(*this, Run, PadSwitch, TEXT("the Menu button closed the menu opened after the mouse"));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The Menu button closes the pause menu opened after the mouse"), TEXT("Cancel"));
	AddStep(Run, [this, Run, PadSwitch]()
	{
		const bool bLook = BFSmokeTestPadSwitch::CheckLookStays(*this, *Run, *PadSwitch, TEXT("The pause menu closed with the pad after the mouse"), true);
		return BFSmokeTestPadSwitch::MoveMouse(*this, *Run, *PadSwitch, TEXT("after the pause")) && bLook;
	});
	BFSmokeTestPadSwitch::AddSettle(*this, Run, PadSwitch, TEXT("the mouse move after the pause"));
	AddStep(Run, [this, Run, PadSwitch]()
	{
		const bool bMouse = BFSmokeTestPadSwitch::CheckMouseTurns(*this, *Run, *PadSwitch, TEXT("After the pause"));
		return BFSmokeTestPadSwitch::HoldStick(*this, *Run, *PadSwitch, 1.f) && bMouse;
	});
	BFSmokeTestPadSwitch::AddSettle(*this, Run, PadSwitch, TEXT("the stick held after the pause"));
	AddStep(Run, [this, Run, PadSwitch]()
	{
		const bool bStick = BFSmokeTestPadSwitch::CheckStickTurns(*this, *Run, *PadSwitch, TEXT("After the pause"));
		const bool bLetGo = BFSmokeTestPadSwitch::HoldStick(*this, *Run, *PadSwitch, 0.f);
		return BFSmokeTestPadSwitch::MoveMouse(*this, *Run, *PadSwitch, TEXT("before the last switch")) && bStick && bLetGo;
	});
	BFSmokeTestPadSwitch::AddSettle(*this, Run, PadSwitch, TEXT("the mouse move before the last switch"));
	AddStep(Run, [this, Run, PadSwitch]()
	{
		const bool bMouse = BFSmokeTestPadSwitch::CheckMouseTurns(*this, *Run, *PadSwitch, TEXT("Before the last switch"));
		return BFSmokeTestPadSwitch::SwitchToPad(*this, *Run, *PadSwitch, TEXT("after the stick")) && bMouse;
	});
	BFSmokeTestPadSwitch::AddSettle(*this, Run, PadSwitch, TEXT("the switch to the pad after the stick"));
	AddStep(Run, [this, Run, PadSwitch]() { return BFSmokeTestPadSwitch::CheckLookStays(*this, *Run, *PadSwitch, TEXT("The switch to the pad after the stick"), true); });
	// Locked on to the dragon, the mouse delta goes to the lock-on's point switch (ABFPlayerCharacter::LookMouse). The same switches, and
	// the pause menu opened and closed with the pad after the mouse, leave the target, the point and the look alone.
	BFSmokeTestPadSwitch::AddInputPause(*this, Run);
	AddStep(Run, [this, Run, PadSwitch]()
	{
		BFSmokeTestPadSwitch::Remember(*Run, *PadSwitch);
		return BFSmokeTestPadSwitch::BringToDragon(*this, *Run);
	});
	BFSmokeTestPadSwitch::AddSettle(*this, Run, PadSwitch, TEXT("the player came to the dragon"));
	TSharedRef<FKey> LockOnKey = MakeShared<FKey>();
	AddStep(Run, [this, Run, LockOnKey]() { return BFSmokeTestPadSwitch::PressLockOn(*this, *Run, *LockOnKey); });
	BFSmokeTestPadSwitch::AddSettle(*this, Run, PadSwitch, TEXT("the Lock-On button"));
	AddStep(Run, [this, Run, LockOnKey]() { return BFSmokeTestPadSwitch::CheckLockedOnToDragon(*this, *Run, *LockOnKey); });
	// The dragon is waking. Its spine carries the lock-on point out of the yaw dead zone, and the look follows it, farther in longer frames. Held
	// in its pose, only the switches and the menu below could turn the look.
	AddStep(Run, [Run, PadSwitch]()
	{
		Run->Dragon->GetMesh()->bPauseAnims = true;
		BFSmokeTestPadSwitch::Remember(*Run, *PadSwitch);
		return true;
	});
	// The lock-on camera turns the look to the dragon first.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the look rests on the dragon"), StateTimeout, [Run, PadSwitch]()
	{
		if (BFSmokeTestPadSwitch::TurnSince(*Run, *PadSwitch) > BFSmokeTestPadSwitch::RestTolerance)
		{
			BFSmokeTestPadSwitch::Remember(*Run, *PadSwitch);
		}
		return GFrameCounter >= PadSwitch->Frame + BFSmokeTestPadSwitch::RestFrames;
	}));
	// Q-054: the lock-on turns the look by where the point is on screen. A shake moves it there, far out of the yaw dead zone.
	AddStep(Run, [this, Run, PadSwitch]() { return BFSmokeTestPadSwitch::StartShake(*this, *Run, *PadSwitch); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the shake locked on turns the view and ends"), StateTimeout, [Run, PadSwitch]() { return BFSmokeTestPadSwitch::WatchShake(*Run, *PadSwitch); }));
	AddStep(Run, [this, Run, PadSwitch]() { return BFSmokeTestPadSwitch::CheckLookStays(*this, *Run, *PadSwitch, TEXT("The shake locked on")); });
	AddStep(Run, [this, Run, PadSwitch]() { return BFSmokeTestPadSwitch::MoveMouse(*this, *Run, *PadSwitch, TEXT("locked on"), BFSmokeTestPadSwitch::LockedMouseStep); });
	BFSmokeTestPadSwitch::AddSettle(*this, Run, PadSwitch, TEXT("the mouse move locked on"));
	AddStep(Run, [this, Run, PadSwitch]()
	{
		BFSmokeTestPadSwitch::RememberLockOn(*Run, *PadSwitch);
		return BFSmokeTestPadSwitch::SwitchToPad(*this, *Run, *PadSwitch, TEXT("locked on"));
	});
	BFSmokeTestPadSwitch::AddSettle(*this, Run, PadSwitch, TEXT("the switch to the pad locked on"));
	AddStep(Run, [this, Run, PadSwitch]()
	{
		const bool bLock = BFSmokeTestPadSwitch::CheckLockOnStays(*this, *Run, *PadSwitch, TEXT("The switch to the pad locked on"));
		const bool bLook = BFSmokeTestPadSwitch::CheckLookStays(*this, *Run, *PadSwitch, TEXT("The switch to the pad locked on"), true);
		return BFSmokeTestPadSwitch::MoveMouse(*this, *Run, *PadSwitch, TEXT("locked on before the pause"), BFSmokeTestPadSwitch::LockedMouseStep) && bLock && bLook;
	});
	BFSmokeTestPadSwitch::AddSettle(*this, Run, PadSwitch, TEXT("the mouse move locked on before the pause"));
	AddStep(Run, [this, Run, PadSwitch]()
	{
		const bool bMouse = TestFalse(TEXT("Locked on before the pause: the mouse is in use"), BFSmokeTestPause::IsUsingPad(*Run));
		BFSmokeTestPadSwitch::RememberLockOn(*Run, *PadSwitch);
		BFSmokeTestPadSwitch::Remember(*Run, *PadSwitch);
		BFSmokeTestPadSwitch::HandCursorToCommonUI();
		return BFSmokeTestPause::KeyDown(*this, *Run, BFSmokeTestPause::PauseKey(), false, TEXT("to open locked on after the mouse")) && bMouse;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the Menu button opens the pause menu locked on after the mouse"), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseMenuReady(*Run); }));
	AddStep(Run, [this, Run, PadSwitch]()
	{
		const bool bLock = BFSmokeTestPadSwitch::CheckLockOnStays(*this, *Run, *PadSwitch, TEXT("The pause menu opened with the pad locked on after the mouse"));
		const bool bLook = BFSmokeTestPadSwitch::CheckLookStays(*this, *Run, *PadSwitch, TEXT("The pause menu opened with the pad locked on after the mouse"), true);
		return BFSmokeTestPause::KeyUp(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("that opened the menu locked on")) && bLock && bLook;
	});
	BFSmokeTestPadSwitch::AddSettle(*this, Run, PadSwitch, TEXT("the Menu button that opened the menu locked on comes up"));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The Menu button opens the pause menu locked on"), TEXT("Open"));
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::KeyDown(*this, *Run, BFSmokeTestPause::PauseKey(), false, TEXT("to close locked on")); });
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::KeyUp(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("to close locked on")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the Menu button closes the pause menu opened locked on"), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseClosed(*Run); }));
	BFSmokeTestPadSwitch::AddSettle(*this, Run, PadSwitch, TEXT("the Menu button closed the menu opened locked on"));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The Menu button closes the pause menu opened locked on"), TEXT("Cancel"));
	AddStep(Run, [this, Run, PadSwitch]()
	{
		const bool bLock = BFSmokeTestPadSwitch::CheckLockOnStays(*this, *Run, *PadSwitch, TEXT("The pause menu closed with the pad locked on after the mouse"));
		const bool bLook = BFSmokeTestPadSwitch::CheckLookStays(*this, *Run, *PadSwitch, TEXT("The pause menu closed with the pad locked on after the mouse"), true);
		Run->Player->GetLockOn()->ClearLockOn();
		Run->Dragon->GetMesh()->bPauseAnims = false;
		return bLock && bLook;
	});
	// The keyboard: the switch from the pad to it, and the pause menu opened with Esc and closed with Enter on the continue button.
	AddStep(Run, [this, Run, PadSwitch]()
	{
		BFSmokeTestPadSwitch::Remember(*Run, *PadSwitch);
		return BFSmokeTestPadSwitch::PressUnusedKey(*this, *Run);
	});
	BFSmokeTestPadSwitch::AddSettle(*this, Run, PadSwitch, TEXT("the switch from the pad to the keyboard"));
	AddStep(Run, [this, Run, PadSwitch]()
	{
		const bool bLook = BFSmokeTestPadSwitch::CheckLookStays(*this, *Run, *PadSwitch, TEXT("The switch from the pad to the keyboard"), false);
		BFSmokeTestPadSwitch::Remember(*Run, *PadSwitch);
		return BFSmokeTestPadSwitch::SendEscToPlayerInput(*this, *Run, true) && bLook;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("Esc opens the pause menu"), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseMenuReady(*Run); }));
	AddStep(Run, [this, Run, PadSwitch]()
	{
		const bool bLook = BFSmokeTestPadSwitch::CheckLookStays(*this, *Run, *PadSwitch, TEXT("The pause menu opened with Esc"), false);
		return BFSmokeTestPadSwitch::SendEscToPlayerInput(*this, *Run, false) && bLook;
	});
	BFSmokeTestPadSwitch::AddSettle(*this, Run, PadSwitch, TEXT("Esc that opened the menu comes up"));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("Esc opens the pause menu"), TEXT("Open"));
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, EKeys::Enter, TEXT("on the continue button opened with Esc")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("Enter on the continue button closes the pause menu opened with Esc"), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseClosed(*Run); }));
	BFSmokeTestPadSwitch::AddSettle(*this, Run, PadSwitch, TEXT("Enter closed the menu opened with Esc"));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("Enter on the continue button opened with Esc"), TEXT("Confirm"));
	AddStep(Run, [this, Run, PadSwitch]()
	{
		const bool bLook = BFSmokeTestPadSwitch::CheckLookStays(*this, *Run, *PadSwitch, TEXT("The pause menu opened with Esc, closed with Enter"), false);
		return BFSmokeTestPadSwitch::SwitchToPad(*this, *Run, *PadSwitch, TEXT("before the setup")) && bLook;
	});
	BFSmokeTestPadSwitch::AddSettle(*this, Run, PadSwitch, TEXT("the switch to the pad before the setup"));
	AddStep(Run, [this, Run, PadSwitch]() { return BFSmokeTestPadSwitch::CheckLookStays(*this, *Run, *PadSwitch, TEXT("The switch to the pad before the setup"), true); });
	AddStep(Run, [this, Run, PauseLeftover]()
	{
		return BFSmokeTestLeftover::StartHolding(*this, *Run, *PauseLeftover, BFSmokeTestLeftover::EButtons::Keys);
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the held dodge key sprints before the pause"), BFSmokeTestLeftover::HoldTimeout, [Run]()
	{
		return BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Sprint);
	}));
	AddStep(Run, [this, Run, PauseLeftover]() { return BFSmokeTestLeftover::HoldGuard(*this, *Run, *PauseLeftover); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the held guard key raises the guard before the pause"), BFSmokeTestLeftover::HoldTimeout, [Run]()
	{
		return BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Guard);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the player locks on to the target before the pause"), BFSmokeTestLeftover::LockOnTimeout, [Run, PauseLeftover]()
	{
		return BFSmokeTestLeftover::TryLockOn(*Run, *PauseLeftover);
	}));
	AddStep(Run, [this, Run, PauseLeftover, PauseAttackKey]()
	{
		ABFPlayerCharacter* Player = Run->Player.Get();
		ABFBossCharacter* Dragon = Run->Dragon.Get();
		if (!TestNotNull(TEXT("The player is there before the pause restart"), Player) || !TestNotNull(TEXT("The dragon is there before the pause restart"), Dragon))
		{
			return false;
		}
		Player->GetAbilitySystemComponent()->SetNumericAttributeBase(UBFPlayerAttributeSet::GetFlaskChargesAttribute(), 0.f);
		Dragon->SetActorLocation(Run->DragonStartLocation + DragonDisplacement, false, nullptr, ETeleportType::TeleportPhysics);
		const float PlayerMoved = FVector::Dist(Player->GetActorLocation(), Run->PlayerStartLocation);
		const float DragonMoved = FVector::Dist(Dragon->GetActorLocation(), Run->DragonStartLocation);
		const bool bMovedOff = TestTrue(FString::Printf(TEXT("Before the pause restart: the player is off the player start (by %.1f cm)"), PlayerMoved), PlayerMoved > LocationTolerance)
			& TestTrue(FString::Printf(TEXT("Before the pause restart: the dragon is off its start (by %.1f cm)"), DragonMoved), DragonMoved > LocationTolerance);
		const bool bDirty = BFSmokeTestLeftover::StartAttackAndEffect(*this, *Run, *PauseLeftover);
		const UInputAction* AttackAction = BFSmokeTestLeftover::FindAbilityAction(*Player->InputConfig, BFGameplayTags::InputTag_Attack_Light);
		*PauseAttackKey = BFSmokeTestLeftover::FindPadKey(*Player, AttackAction);
		if (!TestTrue(FString::Printf(TEXT("IMC_Player has a pad button for the light attack (%s)"), *PauseAttackKey->ToString()), PauseAttackKey->IsValid()))
		{
			return false;
		}
		BFSmokeTestLeftover::SendKeyDown(PauseLeftover->SlateUser, *PauseAttackKey, false);
		return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("to restart")) && bMovedOff && bDirty;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the pause menu opens over the dirty run"), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseMenuReady(*Run); }));
	AddStep(Run, [this, Run, Pause, PauseAttackKey, PauseLeftover]()
	{
		const bool bOpen = BFSmokeTestPause::CheckOpen(*this, *Run, *Pause, TEXT("Opened over the dirty run"));
		FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(*PauseAttackKey, FModifierKeysState(), PauseLeftover->SlateUser, false, 0, 0));
		return BFSmokeTestPause::Press(*this, *Run, EKeys::Down, TEXT("to the restart button")) && bOpen;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the down arrow moves the focus to the restart button"), StateTimeout, [Run]()
	{
		return BFSmokeTestPause::IsPauseMenuReady(*Run, &UBFPauseMenuWidget::GetRestartButton);
	}));
	AddStep(Run, [this, Run]()
	{
		TestEqual(TEXT("Retry count before the pause restart"), RetryCount(*Run), 2);
		return BFSmokeTestPause::Press(*this, *Run, EKeys::Enter, TEXT("on the restart button"));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the restart from the pause menu starts"), RetryTimeout, [Run]() { return RetryCount(*Run) == 3; }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the dragon sleeps in Dormant after the pause restart"), StateTimeout, [Run]() { return IsDragonIn(*Run, DormantState); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the pause menu leaves the menu layer after the restart"), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseClosed(*Run); }));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The restart from the pause menu"), TEXT("Open Move Confirm"));
	AddStep(Run, [this, Run, PauseLeftover, PauseAttackKey]()
	{
		const bool bReset = CheckRunReset(*this, *Run, 3);
		const bool bClosed = BFSmokeTestPause::CheckClosed(*this, *Run, TEXT("After the pause restart"));
		const bool bClean = BFSmokeTestLeftover::ExpectClean(*this, *Run, *PauseLeftover, TEXT("After the pause restart"));
		const ABFPlayerController* Controller = Cast<ABFPlayerController>(FindController(*Run));
		const bool bKept = TestNotNull(TEXT("After the pause restart: the player controller is the game's"), Controller)
			&& TestTrue(TEXT("After the pause restart: the guard and dodge buttons held through it are kept inert"), Controller->IsKeyKeptInert(PauseLeftover->GuardKey)
				&& Controller->IsKeyKeptInert(PauseLeftover->DodgeKey))
			&& TestFalse(TEXT("After the pause restart: the light attack button let go of under the menu is not kept inert"), Controller->IsKeyKeptInert(*PauseAttackKey));
		BFSmokeTestLeftover::StartClean(*Run, *PauseLeftover);
		return bReset && bClosed && bClean && bKept;
	});
	BFSmokeTestLeftover::AddWaitWhileClean(*this, Run, PauseLeftover, TEXT("after the pause restart"));
	AddStep(Run, [this, Run, PauseLeftover, PauseAttackKey]()
	{
		const bool bClean = BFSmokeTestLeftover::ExpectClean(*this, *Run, *PauseLeftover, TEXT("A moment after the pause restart"));
		if (AActor* Target = PauseLeftover->LockOnTarget.Get())
		{
			Target->Destroy();
		}
		return BFSmokeTestPause::Press(*this, *Run, *PauseAttackKey, TEXT("the light attack after the restart")) && bClean;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the light attack button let go of under the menu attacks on its first press after the restart"),
		BFSmokeTestLeftover::HoldTimeout, [Run]() { return BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Attack); }));
	// Let go of and pressed again, the guard button held through the restart raises the guard.
	AddStep(Run, [this, Run, PauseLeftover]()
	{
		BFSmokeTestLeftover::LetGoKey(*PauseLeftover, PauseLeftover->GuardKey);
		return BFSmokeTestLeftover::HoldGuard(*this, *Run, *PauseLeftover);
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the guard button pressed again after the pause restart raises the guard"), BFSmokeTestLeftover::HoldTimeout, [Run]()
	{
		return BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Guard);
	}));
	AddStep(Run, [this, Run, PauseLeftover]() { return BFSmokeTestLeftover::ReleaseAll(*this, *Run, *PauseLeftover); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the guard is down after letting go of the buttons held through the pause restart"), BFSmokeTestLeftover::WaitTimeout, [Run, PauseLeftover]()
	{
		return GFrameCounter >= PauseLeftover->ReleasedFrame + 2 && !BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Guard)
			&& !BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Attack);
	}));

	// Q-007 review: what keys held as the menu opens or under it do once it closes.
	// - The left stick, pushed and sent every frame as a pad sends it, goes on moving after the continue button and after the restart.
	// - A keyboard move key held with no repeats, as when another key was pressed after it, stops after both and must be pressed again.
	// - A pad button goes down while the controls guide waits to take the input and comes up once it has: the game does not take that
	//   press after the menu closes.
	// Both come from the flushes of the pressed keys when a menu takes the input. The game viewport flushes when it loses the focus to
	// the menu, and CommonUI flushes on the first frame the world runs (the restart flushes too). With CommonUI's flush off alone the
	// result is the same. With both off the run fails earlier, at the held Menu button.
	struct FKeysThrough
	{
		~FKeysThrough() { StopStick(); }
		void StopStick()
		{
			if (StickHandle.IsValid())
			{
				FTSTicker::RemoveTicker(StickHandle);
				StickHandle.Reset();
			}
		}
		int32 SlateUser = 0;
		FKey AttackKey;
		TWeakObjectPtr<const UInputAction> MoveAction;
		uint64 Frame = 0;
		bool bAttackSeen = false;
		FTSTicker::FDelegateHandle StickHandle;
	};
	const auto SendStick = [](int32 SlateUser, float Value)
	{
		FSlateApplication::Get().ProcessAnalogInputEvent(FAnalogInputEvent(EKeys::Gamepad_LeftY, FModifierKeysState(), SlateUser, false, 0, 0, Value));
	};
	TSharedRef<FKeysThrough> Through = MakeShared<FKeysThrough>();
	const auto MoveValue = [](const FRun& R, const FKeysThrough& T)
	{
		const ABFPlayerCharacter* Player = R.Player.Get();
		const UEnhancedInputLocalPlayerSubsystem* Input = Player ? BFSmokeTestLeftover::FindInput(*Player) : nullptr;
		const UEnhancedPlayerInput* PlayerInput = Input ? Input->GetPlayerInput() : nullptr;
		return PlayerInput && T.MoveAction.IsValid() ? PlayerInput->GetActionValue(T.MoveAction.Get()).Get<FVector2D>() : FVector2D::ZeroVector;
	};
	const auto HoldMoveThroughPause = [this, Run, Through, MoveValue, SendStick](const TCHAR* Path, bool bRestart, bool bStick)
	{
		AddStep(Run, [this, Run, Through, Path, bStick, SendStick]()
		{
			UE_LOG(LogBossFight, Log, TEXT("BFSmoke pause move %s down before %s"), bStick ? TEXT("stick") : TEXT("key"), Path);
			if (bStick)
			{
				Through->StickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Through, SendStick](float)
				{
					SendStick(Through->SlateUser, 1.f);
					return true;
				}));
			}
			else
			{
				BFSmokeTestLeftover::SendKeyDown(Through->SlateUser, EKeys::W, false);
			}
			return true;
		});
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, FString::Printf(TEXT("the move input moves the player before the pause (%s)"), Path), StateTimeout, [Run, Through, MoveValue]()
		{
			return MoveValue(*Run, *Through).Size() > 0.5;
		}));
		AddStep(Run, [this, Run, Path]() { return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), Path); });
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, FString::Printf(TEXT("the pause menu opens with the move input held (%s)"), Path), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseMenuReady(*Run); }));
		if (bRestart)
		{
			AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, EKeys::Down, TEXT("to the restart button with the move input held")); });
			ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the down arrow moves the focus to the restart button with the move input held"), StateTimeout, [Run]()
			{
				return BFSmokeTestPause::IsPauseMenuReady(*Run, &UBFPauseMenuWidget::GetRestartButton);
			}));
		}
		AddStep(Run, [this, Run, Path]() { return BFSmokeTestPause::Press(*this, *Run, EKeys::Enter, Path); });
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, FString::Printf(TEXT("the pause menu closes with the move input held (%s)"), Path), RetryTimeout, [Run]()
		{
			return BFSmokeTestPause::IsPauseClosed(*Run) && !BFSmokeTestPause::IsWorldPaused(*Run);
		}));
		AddStep(Run, [Through]() { Through->Frame = GFrameCounter; return true; });
		BFSmokeTestMenu::AddSoundCheck(*this, Run, FString::Printf(TEXT("The pause menu with the move input held (%s)"), Path), bRestart ? TEXT("Open Move Confirm") : TEXT("Open Confirm"));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, FString::Printf(TEXT("ten frames after the close with the move input held (%s)"), Path), StateTimeout, [Through]()
		{
			return GFrameCounter >= Through->Frame + 10;
		}));
		AddStep(Run, [this, Run, Through, MoveValue, Path, bStick, SendStick]()
		{
			const FVector2D Value = MoveValue(*Run, *Through);
			UE_LOG(LogBossFight, Log, TEXT("BFSmoke pause move %s after %s value=%s retries=%d"), bStick ? TEXT("stick") : TEXT("key"), Path, *Value.ToString(), RetryCount(*Run));
			const bool bAsRule = bStick
				? TestTrue(FString::Printf(TEXT("The stick held through %s still moves the player (%s)"), Path, *Value.ToString()), Value.Size() > 0.5)
				: TestTrue(FString::Printf(TEXT("The W key held with no repeats through %s no longer moves the player (%s)"), Path, *Value.ToString()), Value.IsNearlyZero());
			if (bStick)
			{
				Through->StopStick();
				SendStick(Through->SlateUser, 0.f);
			}
			else
			{
				FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(EKeys::W, FModifierKeysState(), Through->SlateUser, false, 0, 0));
			}
			Through->Frame = GFrameCounter;
			return bAsRule;
		});
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, FString::Printf(TEXT("the move input is let go (%s)"), Path), StateTimeout, [Run, Through, MoveValue]()
		{
			return GFrameCounter >= Through->Frame + 2 && MoveValue(*Run, *Through).IsNearlyZero();
		}));
	};
	AddStep(Run, [this, Run, Through]()
	{
		const ABFPlayerCharacter* Player = Run->Player.Get();
		const APlayerController* Controller = FindController(*Run);
		if (!TestNotNull(TEXT("The player is there for the keys held through the pause"), Player) || !TestNotNull(TEXT("The controller is there for the keys"), Controller)
			|| !TestNotNull(TEXT("The player has an input config"), Player->InputConfig.Get()))
		{
			return false;
		}
		Through->SlateUser = Controller->GetLocalPlayer()->GetSlateUser()->GetUserIndex();
		Through->MoveAction = Player->InputConfig->FindNativeInputAction(BFGameplayTags::InputTag_Move);
		Through->AttackKey = BFSmokeTestLeftover::FindPadKey(*Player, BFSmokeTestLeftover::FindAbilityAction(*Player->InputConfig, BFGameplayTags::InputTag_Attack_Light));
		return TestTrue(TEXT("The move action and the light attack pad button are there"), Through->MoveAction.IsValid() && Through->AttackKey.IsValid());
	});
	HoldMoveThroughPause(TEXT("the continue button"), false, false);
	HoldMoveThroughPause(TEXT("the restart button"), true, false);
	HoldMoveThroughPause(TEXT("the continue button with the stick"), false, true);
	HoldMoveThroughPause(TEXT("the restart button with the stick"), true, true);

	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("to open the guide with a pad button going down")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the pause menu opens for the waiting guide"), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseMenuReady(*Run); }));
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, EKeys::Down, TEXT("to the restart button for the waiting guide")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the focus is on the restart button for the waiting guide"), StateTimeout, [Run]()
	{
		return BFSmokeTestPause::IsPauseMenuReady(*Run, &UBFPauseMenuWidget::GetRestartButton);
	}));
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, EKeys::Down, TEXT("to the controls button for the waiting guide")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the focus is on the controls button for the waiting guide"), StateTimeout, [Run]()
	{
		return BFSmokeTestPause::IsPauseMenuReady(*Run, &UBFPauseMenuWidget::GetControlsButton);
	}));
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, EKeys::Enter, TEXT("on the controls button for the waiting guide")); });
	// The guide waits on the menu layer while the pause menu under it leaves the input: the world stands, and the input is the game's.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the controls guide waits, not yet active, with the game taking the input"), StateTimeout, [Run]()
	{
		const UBFControlsGuideWidget* Guide = BFSmokeTestPause::FindControlsGuide(*Run);
		return Guide && !Guide->IsActivated() && InputModeName(*Run) == TEXT("Game") && BFSmokeTestPause::IsWorldPaused(*Run);
	}));
	AddStep(Run, [this, Run, Through]()
	{
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pause attack key down under the waiting guide key=%s input=%s menus=%d paused=%d"), *Through->AttackKey.ToString(), *InputModeName(*Run),
			MenuCount(*Run), BFSmokeTestPause::IsWorldPaused(*Run) ? 1 : 0);
		BFSmokeTestLeftover::SendKeyDown(Through->SlateUser, Through->AttackKey, false);
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the controls guide takes the input"), StateTimeout, [Run]()
	{
		const UBFControlsGuideWidget* Guide = BFSmokeTestPause::FindControlsGuide(*Run);
		return Guide && Guide->IsActivated() && InputModeName(*Run) == TEXT("Menu") && MenuCount(*Run) == 2;
	}));
	AddStep(Run, [this, Run, Through]()
	{
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pause attack key up under the guide key=%s input=%s"), *Through->AttackKey.ToString(), *InputModeName(*Run));
		FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(Through->AttackKey, FModifierKeysState(), Through->SlateUser, false, 0, 0));
		return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("to close the guide after the pad button came up"));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the Menu button closes the guide after the pad button came up"), StateTimeout, [Run]()
	{
		return BFSmokeTestPause::IsPauseClosed(*Run) && !BFSmokeTestPause::IsWorldPaused(*Run);
	}));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The guide opened and closed around a pad button"), TEXT("Open Move Move Confirm Cancel"));
	AddStep(Run, [Through]() { Through->Frame = GFrameCounter; Through->bAttackSeen = false; return true; });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("ten frames after the close with the pad button up"), StateTimeout, [Run, Through]()
	{
		Through->bAttackSeen |= BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Attack);
		return GFrameCounter >= Through->Frame + 10;
	}));
	AddStep(Run, [this, Through]()
	{
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pause attack after the guide closed seen=%d"), Through->bAttackSeen ? 1 : 0);
		return TestFalse(TEXT("A pad button pressed while the guide waited and let go under it does not attack after the close"), Through->bAttackSeen);
	});

	// Q-021 review: the player dies while the result menu is open, once its band is fully shown. The death wins: the black image goes, the
	// fight HUD is back for the death banner, and the death's own menu follows (Q-025). From here to the short victory the results stay short.
	TSharedRef<int32> RetriesBeforeMenuDeath = MakeShared<int32>(-1);
	AddStep(Run, [this, Run, RetriesBeforeMenuDeath]()
	{
		ABFBossCharacter* Dragon = Run->Dragon.Get();
		if (!TestNotNull(TEXT("The dragon is there for the victory before the death on the result menu"), Dragon))
		{
			return false;
		}
		TestEqual(TEXT("No menu is open before the victory before the death on the result menu"), MenuCount(*Run), 0);
		*RetriesBeforeMenuDeath = RetryCount(*Run);
		Run->BlackoutWhenMenuOpened = -1.f;
		ShortenResults(*this, *Run);
		SetHP(*Dragon->GetAbilitySystemComponent(), 0.f);
		const UBFFightFlowSubsystem* Flow = FindFlow(*Run);
		return TestTrue(TEXT("The fight flow knows the boss is defeated before the death on the result menu"), Flow && Flow->IsBossDefeated());
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the victory banner before the death on the result menu is on screen"), VictoryBannerTimeout, [Run]()
	{
		return IsVictoryBannerOnScreen(*Run);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the result menu opens for the death on it"), StateTimeout, [Run]()
	{
		const UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		const ABFHUD* HUD = FindHUD(*Run);
		if (!Menu || !Menu->IsActivated() || !HUD || !HUD->GetResultMenu() || !HUD->GetResultMenu()->IsOpen())
		{
			return false;
		}
		Run->BlackoutWhenMenuOpened = HUD->GetResultMenu()->GetBlackoutOpacity();
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the result menu's band shows for the death on it"), StateTimeout, [Run]() { return IsResultPromptShown(*Run); }));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The result menu opens for the death on it"), TEXT("Open"));
	AddStep(Run, [this, Run]()
	{
		const bool bScreen = CheckResultMenuScreen(*this, *Run, TEXT("Before the death on the result menu"));
		ABFPlayerCharacter* Player = Run->Player.Get();
		if (!TestNotNull(TEXT("The player is there to die on the result menu"), Player))
		{
			return false;
		}
		SetHP(*Player->GetAbilitySystemComponent(), 0.f);
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke player killed on the result menu hp=%.2f"), HP(*Player->GetAbilitySystemComponent()));
		return TestEqual(TEXT("The player's HP after dying on the result menu"), HP(*Player->GetAbilitySystemComponent()), 0.f) && bScreen;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the death banner after the death on the result menu is on screen"), StateTimeout, [Run, RetriesBeforeMenuDeath]()
	{
		return IsDeathBannerOnScreen(*Run) && RetryCount(*Run) == *RetriesBeforeMenuDeath && MenuCount(*Run) == 0;
	}));
	AddStep(Run, [this, Run]()
	{
		const ABFHUD* HUD = FindHUD(*Run);
		const UBFResultMenuViewModel* ViewModel = HUD ? HUD->GetResultMenu() : nullptr;
		const bool bGone = CheckResultMenuGone(*this, *Run, TEXT("During the death banner after the death on the result menu"));
		const bool bBlackout = TestEqual(TEXT("During the death banner after the death on the result menu: the blackout is 0"),
			ViewModel ? ViewModel->GetBlackoutOpacity() : -1.f, 0.f);
		const bool bClosed = TestFalse(TEXT("During the death banner after the death on the result menu: the result menu's view model is closed"), ViewModel && ViewModel->IsOpen());
		const bool bBanner = TestTrue(TEXT("During the death banner after the death on the result menu: the death banner is on screen"), IsDeathBannerOnScreen(*Run));
		return bGone && bBlackout && bClosed && bBanner;
	});
	TSharedRef<FKey> WalkKey = MakeShared<FKey>();
	const auto CheckWalks = [this, Run](const TCHAR* When, bool bWalks) -> bool
	{
		const ABFPlayerCharacter* Player = Run->Player.Get();
		const float Speed = Player->GetCharacterMovement()->MaxWalkSpeed;
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke walk key %s max_speed=%.1f walk=%.1f run=%.1f"), When, Speed, Player->MovementSettings->WalkSpeed, Player->MovementSettings->RunSpeed);
		return TestTrue(FString::Printf(TEXT("%s: the stick is pushed"), When), Player->GetMoveInput().Size() > 0.9)
			&& TestEqual(FString::Printf(TEXT("%s: the player's top speed"), When), Speed, bWalks ? Player->MovementSettings->WalkSpeed : Player->MovementSettings->RunSpeed);
	};
	// Presses the walk key down, and sees that the player walks with it.
	const auto AddHoldWalkKey = [this, Run, PadFrame, WalkKey, CheckWalks](const TCHAR* When)
	{
		AddStep(Run, [this, Run, PadFrame, WalkKey]()
		{
			ABFPlayerCharacter* Player = Run->Player.Get();
			const APlayerController* Controller = FindController(*Run);
			if (!TestNotNull(TEXT("The player is there to hold the walk key"), Player) || !TestNotNull(TEXT("The player has a controller to hold the walk key"), Controller))
			{
				return false;
			}
			const UInputAction* WalkAction = Player->InputConfig->FindNativeInputAction(BFGameplayTags::InputTag_Walk);
			for (const FEnhancedActionKeyMapping& Mapping : Player->DefaultMappingContext->GetMappings())
			{
				if (Mapping.Action == WalkAction && !WalkKey->IsValid())
				{
					*WalkKey = Mapping.Key;
				}
			}
			if (!TestTrue(FString::Printf(TEXT("IMC_Player has a key for the walk (%s)"), *WalkKey->ToString()), WalkKey->IsValid()))
			{
				return false;
			}
			BFSmokeTestLeftover::SendKeyDown(Controller->GetLocalPlayer()->GetSlateUser()->GetUserIndex(), *WalkKey, false);
			Player->ApplyMoveInput(FVector2D(0.0, 1.0));
			*PadFrame = GFrameCounter;
			return true;
		});
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, FString::Printf(TEXT("two frames after the walk key went down (%s)"), When), StateTimeout, [PadFrame]() { return GFrameCounter >= *PadFrame + 2; }));
		AddStep(Run, [Run, CheckWalks, When]()
		{
			const bool bWalks = CheckWalks(When, true);
			Run->Player->ApplyMoveInput(FVector2D::ZeroVector);
			return bWalks;
		});
	};
	const auto AddCheckRuns = [this, Run, PadFrame, CheckWalks](const TCHAR* When)
	{
		AddStep(Run, [Run, PadFrame]()
		{
			Run->Player->ApplyMoveInput(FVector2D(0.0, 1.0));
			*PadFrame = GFrameCounter;
			return true;
		});
		ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, FString::Printf(TEXT("two frames after the player moves without the walk key (%s)"), When), StateTimeout, [PadFrame]() { return GFrameCounter >= *PadFrame + 2; }));
		AddStep(Run, [Run, CheckWalks, When]()
		{
			CheckWalks(When, false);
			Run->Player->ApplyMoveInput(FVector2D::ZeroVector);
			return true;
		});
	};
	// Q-025 review: the walk key goes down, and on the menu the application loses the focus. The key comes up unseen, so the restart must
	// not press it again.
	AddHoldWalkKey(TEXT("Under the death banner after the death on the result menu with the walk key held"));
	const TSharedRef<BFSmokeTestDeathMenu::FState> DeathOnMenu = BFSmokeTestDeathMenu::AddOpens(*this, Run, TEXT("The death on the result menu"));
	AddStep(Run, []()
	{
		FSlateApplication& App = FSlateApplication::Get();
		const bool bWasActive = App.IsActive();
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke application loses the focus, was active=%d"), bWasActive ? 1 : 0);
		// The signal comes only with a change.
		App.ProcessApplicationActivationEvent(true);
		App.ProcessApplicationActivationEvent(false);
		App.ProcessApplicationActivationEvent(bWasActive);
		return true;
	});
	BFSmokeTestDeathMenu::AddRestart(*this, Run, DeathOnMenu, TEXT("The death on the result menu"));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the retry after the death on the result menu starts"), RetryTimeout, [Run, RetriesBeforeMenuDeath]()
	{
		return RetryCount(*Run) == *RetriesBeforeMenuDeath + 1;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the dragon sleeps in Dormant after the retry after the death on the result menu"), StateTimeout, [Run]()
	{
		return IsDragonIn(*Run, DormantState);
	}));
	AddStep(Run, [this, Run, RetriesBeforeMenuDeath]()
	{
		const bool bReset = CheckRunReset(*this, *Run, *RetriesBeforeMenuDeath + 1);
		const bool bGone = CheckResultMenuGone(*this, *Run, TEXT("After the retry after the death on the result menu"));
		const bool bMenus = TestEqual(TEXT("No menu is open after the retry after the death on the result menu"), MenuCount(*Run), 0);
		return bReset && bGone && bMenus;
	});

	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The death on the result menu and its retry"), TEXT(""));
	BFSmokeTestResultSound::AddCheck(*this, Run, TEXT("The victory, the death on the result menu and its retry"),
		{ BFSmokeTestResultSound::PlayVictory, BFSmokeTestResultSound::FadeVictory(), BFSmokeTestResultSound::PlayDeath, BFSmokeTestResultSound::FadeDeath() });
	BFSmokeTestResultSound::AddFadeCheck(*this, Run, TEXT("The retry after the death on the result menu"), BFSmokeTestResultSound::DeathSound);
	AddCheckRuns(TEXT("After the restart with the focus lost on the death's menu"));
	AddStep(Run, [Run, WalkKey]()
	{
		const int32 SlateUser = FindController(*Run)->GetLocalPlayer()->GetSlateUser()->GetUserIndex();
		FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(*WalkKey, FModifierKeysState(), SlateUser, false, 0, 0));
		return true;
	});

	// Q-024: the player dies under the victory banner. The victory sound fades out and is gone when the death banner and its sound come.
	TSharedRef<int32> RetriesBeforeBannerDeath = MakeShared<int32>(-1);
	AddStep(Run, [this, Run, RetriesBeforeBannerDeath]()
	{
		ABFBossCharacter* Dragon = Run->Dragon.Get();
		if (!TestNotNull(TEXT("The dragon is there for the victory before the death under its banner"), Dragon))
		{
			return false;
		}
		// The asset's delay, because the sound has to fade out within it.
		if (UBFResultSettings* Short = ShortenResults(*this, *Run))
		{
			Short->DeathBanner.DelaySeconds = ResultSettingsAsset().DeathBanner.DelaySeconds;
		}
		*RetriesBeforeBannerDeath = RetryCount(*Run);
		SetHP(*Dragon->GetAbilitySystemComponent(), 0.f);
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the victory banner before the death under it is on screen"), VictoryBannerTimeout, [Run]()
	{
		return IsVictoryBannerOnScreen(*Run);
	}));
	BFSmokeTestResultSound::AddWaitForSound(*this, Run, TEXT("before the death under the victory banner"), BFSmokeTestResultSound::VictorySound);
	AddStep(Run, [this, Run]()
	{
		ABFPlayerCharacter* Player = Run->Player.Get();
		if (!TestNotNull(TEXT("The player is there to die under the victory banner"), Player))
		{
			return false;
		}
		TestTrue(TEXT("The victory banner is on screen when the player dies under it"), IsVictoryBannerOnScreen(*Run));
		SetHP(*Player->GetAbilitySystemComponent(), 0.f);
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the death banner after the death under the victory banner is on screen"), StateTimeout, [Run]()
	{
		return IsDeathBannerOnScreen(*Run);
	}));
	AddStep(Run, [this, Run]()
	{
		TestFalse(TEXT("The victory sound is gone when the death banner comes on screen"), BFSmokeTestResultSound::IsPlaying(*Run, BFSmokeTestResultSound::VictorySound));
		return true;
	});
	// The walk key goes down here, while the game still has the input, and comes up on the menu, where the player input does not see it.
	AddHoldWalkKey(TEXT("Under the death banner with the walk key held"));
	BFSmokeTestResultSound::AddCheck(*this, Run, TEXT("The death under the victory banner"),
		{ BFSmokeTestResultSound::PlayVictory, BFSmokeTestResultSound::FadeVictory(), BFSmokeTestResultSound::PlayDeath });
	BFSmokeTestResultSound::AddWaitForSound(*this, Run, TEXT("after the death under the victory banner"), BFSmokeTestResultSound::DeathSound);
	const TSharedRef<BFSmokeTestDeathMenu::FState> DeathUnderBanner = BFSmokeTestDeathMenu::AddOpens(*this, Run, TEXT("The death under the victory banner"));
	BFSmokeTestResultSound::AddFadeCheck(*this, Run, TEXT("The death under the victory banner"), BFSmokeTestResultSound::VictorySound);
	AddStep(Run, [Run, WalkKey]()
	{
		const int32 SlateUser = FindController(*Run)->GetLocalPlayer()->GetSlateUser()->GetUserIndex();
		FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(*WalkKey, FModifierKeysState(), SlateUser, false, 0, 0));
		return true;
	});
	BFSmokeTestDeathMenu::AddRestart(*this, Run, DeathUnderBanner, TEXT("The death under the victory banner"));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the retry after the death under the victory banner starts"), RetryTimeout, [Run, RetriesBeforeBannerDeath]()
	{
		return RetryCount(*Run) == *RetriesBeforeBannerDeath + 1;
	}));
	BFSmokeTestResultSound::AddCheck(*this, Run, TEXT("The retry after the death under the victory banner"), { BFSmokeTestResultSound::FadeDeath() });
	BFSmokeTestResultSound::AddFadeCheck(*this, Run, TEXT("The retry after the death under the victory banner"), BFSmokeTestResultSound::DeathSound);
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the dragon sleeps in Dormant after the retry after the death under the victory banner"), StateTimeout, [Run]()
	{
		return IsDragonIn(*Run, DormantState);
	}));

	AddCheckRuns(TEXT("After the restart with the walk key let go on the death's menu"));

	// Q-025: the player dies holding the walk key and the guard and dodge buttons of the pad. The dragon that dies on the
	// death's menu gives no victory. The restart then keeps the guard and the
	// dodge inert until they are pressed again, as the pause menu's restart does, and the walk key still walks. The walk key sends no
	// repeats, as a key does once another was pressed after it.
	TSharedRef<BFSmokeTestLeftover::FState> DeathLeftover = MakeShared<BFSmokeTestLeftover::FState>();
	AddStep(Run, [this, Run, PadFrame, WalkKey]()
	{
		const ABFPlayerCharacter* Player = Run->Player.Get();
		const APlayerController* Controller = Player ? Cast<APlayerController>(Player->GetController()) : nullptr;
		if (!TestNotNull(TEXT("The player has a controller to hold the walk key"), Controller))
		{
			return false;
		}
		const int32 SlateUser = Controller->GetLocalPlayer()->GetSlateUser()->GetUserIndex();
		BFSmokeTestLeftover::SendKeyDown(SlateUser, *WalkKey, false);
		PressKey(*Controller, EKeys::Gamepad_DPad_Up);
		*PadFrame = GFrameCounter;
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("two frames after the walk key went down"), StateTimeout, [PadFrame]() { return GFrameCounter >= *PadFrame + 2; }));
	AddStep(Run, [this, Run, DeathLeftover]()
	{
		return BFSmokeTestLeftover::StartHolding(*this, *Run, *DeathLeftover, BFSmokeTestLeftover::EButtons::Keys);
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the held dodge button sprints before the death"), BFSmokeTestLeftover::HoldTimeout, [Run]()
	{
		return BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Sprint);
	}));
	AddStep(Run, [this, Run, DeathLeftover]() { return BFSmokeTestLeftover::HoldGuard(*this, *Run, *DeathLeftover); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the held guard button raises the guard before the death"), BFSmokeTestLeftover::HoldTimeout, [Run]()
	{
		return BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Guard);
	}));
	AddStep(Run, [this, Run]()
	{
		ShortenResults(*this, *Run);
		GEngine->Exec(Run->World.Get(), TEXT("bf.Cheat.KillPlayer"));
		return TestTrue(TEXT("The player dies with the buttons held"), BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Dead));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the death banner with the buttons held is on screen"), StateTimeout, [Run]()
	{
		return IsDeathBannerOnScreen(*Run);
	}));
	const TSharedRef<BFSmokeTestDeathMenu::FState> HeldDeathMenu = BFSmokeTestDeathMenu::AddOpens(*this, Run, TEXT("The death with the buttons held"));
	AddStep(Run, [this, Run, PadFrame]()
	{
		ABFBossCharacter* Dragon = Run->Dragon.Get();
		if (!TestNotNull(TEXT("The dragon is there to die after the player"), Dragon))
		{
			return false;
		}
		SetHP(*Dragon->GetAbilitySystemComponent(), 0.f);
		*PadFrame = GFrameCounter;
		return TestEqual(TEXT("The dragon dies on the death's menu"), HP(*Dragon->GetAbilitySystemComponent()), 0.f);
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("a few frames after the dragon died on the death's menu"), StateTimeout, [PadFrame]()
	{
		return GFrameCounter >= *PadFrame + BFSmokeTestPause::RefusedFrames;
	}));
	AddStep(Run, [this, Run, HeldDeathMenu]()
	{
		const UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		bool bOk = BFSmokeTestDeathMenu::CheckStillDead(*this, *Run, HeldDeathMenu->Retries, EBFResultPhase::DeathMenu, TEXT("The dragon dead on the death's menu"));
		bOk &= TestFalse(TEXT("The dragon that dies after the player shows no banner"), IsBannerOnScreen(*Run));
		bOk &= TestTrue(TEXT("The death's menu with the dragon dead still has its restart button focused"), Menu && HasFocus(Menu->GetRetryButton(), FindController(*Run)));
		return bOk;
	});
	BFSmokeTestDeathMenu::AddRestart(*this, Run, HeldDeathMenu, TEXT("The death with the buttons held"));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the dragon sleeps in Dormant after the death with the buttons held"), StateTimeout, [Run]() { return IsDragonIn(*Run, DormantState); }));
	AddStep(Run, [this, Run, DeathLeftover, HeldDeathMenu, CheckWalks]()
	{
		const bool bReset = CheckRunReset(*this, *Run, HeldDeathMenu->Retries + 1);
		const bool bClean = BFSmokeTestLeftover::ExpectClean(*this, *Run, *DeathLeftover, TEXT("After the restart from the death's menu"));
		const bool bWalks = CheckWalks(TEXT("After the restart from the death's menu with the walk key held"), true);
		const ABFPlayerController* Controller = Cast<ABFPlayerController>(FindController(*Run));
		TestTrue(TEXT("After the restart from the death's menu: the guard and dodge buttons held through it are kept inert"), Controller
			&& Controller->IsKeyKeptInert(DeathLeftover->GuardKey) && Controller->IsKeyKeptInert(DeathLeftover->DodgeKey));
		BFSmokeTestLeftover::StartClean(*Run, *DeathLeftover);
		return bReset && bClean && bWalks;
	});
	BFSmokeTestLeftover::AddWaitWhileClean(*this, Run, DeathLeftover, TEXT("after the restart from the death's menu"));
	AddStep(Run, [this, Run, DeathLeftover, WalkKey, CheckWalks]()
	{
		const bool bClean = BFSmokeTestLeftover::ExpectClean(*this, *Run, *DeathLeftover, TEXT("A moment after the restart from the death's menu"));
		const bool bWalks = CheckWalks(TEXT("A moment after the restart from the death's menu with the walk key held"), true);
		if (AActor* Target = DeathLeftover->LockOnTarget.Get())
		{
			Target->Destroy();
		}
		FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(*WalkKey, FModifierKeysState(), DeathLeftover->SlateUser, false, 0, 0));
		DeathLeftover->ReleasedFrame = GFrameCounter;
		return bClean && bWalks;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("two frames after the walk key came up"), BFSmokeTestLeftover::WaitTimeout, [DeathLeftover]() { return GFrameCounter >= DeathLeftover->ReleasedFrame + 2; }));
	AddStep(Run, [this, Run, DeathLeftover, CheckWalks]()
	{
		const bool bRuns = CheckWalks(TEXT("After the walk key came up"), false);
		BFSmokeTestLeftover::LetGoKey(*DeathLeftover, DeathLeftover->GuardKey);
		return BFSmokeTestLeftover::HoldGuard(*this, *Run, *DeathLeftover) && bRuns;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the guard button pressed again after the death raises the guard"), BFSmokeTestLeftover::HoldTimeout, [Run]()
	{
		return BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Guard);
	}));
	AddStep(Run, [this, Run, DeathLeftover]() { return BFSmokeTestLeftover::ReleaseAll(*this, *Run, *DeathLeftover); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the guard is down after letting go of the buttons held through the death"), BFSmokeTestLeftover::WaitTimeout, [Run, DeathLeftover]()
	{
		return GFrameCounter >= DeathLeftover->ReleasedFrame + 2 && !BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Guard);
	}));
	// The dragon's death played no victory sound.
	BFSmokeTestResultSound::AddCheck(*this, Run, TEXT("The death with the buttons held"), { BFSmokeTestResultSound::PlayDeath, BFSmokeTestResultSound::FadeDeath() });

	// Q-024: a button chosen on the result menu fades out what is left of the victory sound. The sound is about as long as the time to
	// the first choice, so this HUD gets a copy of the settings with a short banner and a short blackout.
	// The banner has no delay and no fade-in, and its sound still comes.
	// The guard button goes down with the victory and is held through the restart (Q-025 review).
	AddStep(Run, [this, Run, RetriesBeforeBannerDeath, DeathLeftover]()
	{
		ABFBossCharacter* Dragon = Run->Dragon.Get();
		UBFResultSettings* Short = ShortenResults(*this, *Run);
		if (!Short || !TestNotNull(TEXT("The dragon is there for the short victory"), Dragon))
		{
			return false;
		}
		Short->VictoryBanner.DelaySeconds = Short->VictoryBanner.FadeInSeconds = 0.f;
		// The hold lasts the longest frame of the world. A banner that ends in its first frame plays no sound.
		Short->VictoryBanner.HoldSeconds = Run->World->GetWorldSettings()->MaxUndilatedFrameTime;
		Short->VictoryBanner.FadeOutSeconds = 0.1f;
		Short->MenuDelaySeconds = Short->BlackoutSeconds = Short->PromptFadeInSeconds = 0.1f;
		*RetriesBeforeBannerDeath = RetryCount(*Run);
		SetHP(*Dragon->GetAbilitySystemComponent(), 0.f);
		return BFSmokeTestLeftover::HoldGuard(*this, *Run, *DeathLeftover);
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the result menu after the short victory focuses its retry button"), StateTimeout, [Run]()
	{
		const UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		return Menu && IsResultPromptShown(*Run) && InputModeName(*Run) == TEXT("Menu") && HasFocus(Menu->GetRetryButton(), FindController(*Run));
	}));
	AddStep(Run, [this, Run]()
	{
		TestTrue(TEXT("The victory sound still plays when the restart is chosen"), BFSmokeTestResultSound::IsPlaying(*Run, BFSmokeTestResultSound::VictorySound));
		PressKey(*FindController(*Run), EKeys::Enter);
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the retry after the short victory starts"), RetryTimeout, [Run, RetriesBeforeBannerDeath]()
	{
		return RetryCount(*Run) == *RetriesBeforeBannerDeath + 1;
	}));
	BFSmokeTestResultSound::AddCheck(*this, Run, TEXT("The restart chosen while the victory sound plays"), { BFSmokeTestResultSound::PlayVictory, BFSmokeTestResultSound::FadeVictory() });
	BFSmokeTestResultSound::AddFadeCheck(*this, Run, TEXT("The restart chosen while the victory sound plays"), BFSmokeTestResultSound::VictorySound);
	AddStep(Run, [this, Run, DeathLeftover]()
	{
		const ABFPlayerController* Controller = Cast<ABFPlayerController>(FindController(*Run));
		TestTrue(TEXT("After the restart from the victory's menu: the guard button held through it is kept inert"), Controller && Controller->IsKeyKeptInert(DeathLeftover->GuardKey));
		TestFalse(TEXT("After the restart from the victory's menu: the guard button held through it does not raise the guard"), BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Guard));
		BFSmokeTestLeftover::LetGoKey(*DeathLeftover, DeathLeftover->GuardKey);
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the dragon sleeps in Dormant after the short victory"), StateTimeout, [Run]()
	{
		return IsDragonIn(*Run, DormantState) && MenuCount(*Run) == 0;
	}));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The restart after the short victory"), TEXT("Open Confirm"));

	// Q-029: a death before the victory banner takes the result without the victory's sound. The fight is on, so its music ends in
	// that death's time too (Q-082).
	AddStep(Run, [Run]()
	{
		BFSmokeTestIntro::BringNear(*Run);
		return true;
	});
	BFSmokeTestMusic::AddWait(*this, Run, TEXT("the battle music plays before the death before the victory banner"), EBFMusicCue::Play);
	TSharedRef<double> DiedInVictoryAt = MakeShared<double>(0.0);
	AddStep(Run, [this, Run, DiedInVictoryAt]()
	{
		// No result menu, and none of its sounds, while the music's fade is watched.
		if (UBFResultSettings* Short = ShortenResults(*this, *Run))
		{
			Short->MenuDelaySeconds = StateTimeout;
		}
		SetHP(*Run->Dragon->GetAbilitySystemComponent(), 0.f);
		TestTrue(TEXT("The victory waits for its banner when the player dies"), FindHUD(*Run)->GetResultPhase() == EBFResultPhase::Victory && !IsBannerOnScreen(*Run));
		TestTrue(TEXT("The victory fades the battle music when the player dies"), BFSmokeTestMusic::IsCue(*Run, EBFMusicCue::Victory));
		SetHP(*Run->Player->GetAbilitySystemComponent(), 0.f);
		*DiedInVictoryAt = FPlatformTime::Seconds();
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the death banner after the death before the victory banner is on screen"), StateTimeout, [Run]() { return IsDeathBannerOnScreen(*Run); }));
	BFSmokeTestResultSound::AddCheck(*this, Run, TEXT("The death before the victory banner"), { BFSmokeTestResultSound::PlayDeath });
	BFSmokeTestMusic::AddDeathFadeCheck(*this, Run, DiedInVictoryAt);
	// Q-075: the retry opens from black, and the black clears also under a pause that comes in its first frame.
	AddStep(Run, [this, Run]()
	{
		// Q-053: the floor of the Arena takes a mark, and the retry cleans it.
		const UBFFloorMarkSubsystem* Marks = Run->World->GetSubsystem<UBFFloorMarkSubsystem>();
		FGameplayCueParameters Slam;
		Slam.Location = FVector(FVector2D(Run->DragonStartLocation), Run->Dragon->GetMesh()->GetComponentLocation().Z);
		Run->Dragon->GetAbilitySystemComponent()->ExecuteGameplayCue(BFGameplayTags::GameplayCue_Dragon_ClawSlam, Slam);
		TestTrue(TEXT("A slam leaves a mark on the floor of the Arena"), Marks->GetMarks().Num() >= 1);
		Run->World->GetSubsystem<UBFFightFlowSubsystem>()->StartRetry();
		TestEqual(TEXT("The marks on the floor of the Arena after the retry"), Marks->GetMarks().Num(), 0);
		TestEqual(TEXT("The fading marks on the floor of the Arena after the retry"), Marks->GetFadingMarks().Num(), 0);
		RestoreResults(*Run);
		const UBFBlackCoverWidget* Cover = FindHUD(*Run)->GetOpeningCover();
		const bool bBlack = TestTrue(TEXT("The retry covers the screen in black"), Cover && Cover->IsInViewport() && Cover->IsVisible() && Cover->GetRenderOpacity() == 1.f);
		return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("under the black of the retry")) && bBlack;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the black of the retry clears under the pause menu"), StateTimeout, [Run]()
	{
		return BFSmokeTestPause::IsPauseMenuReady(*Run) && BFSmokeTestPause::IsWorldPaused(*Run) && !FindHUD(*Run)->GetOpeningCover()->IsVisible();
	}));
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("to go on after the black of the retry")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the dragon sleeps in Dormant after the death before the victory banner"), StateTimeout, [Run]()
	{
		return IsDragonIn(*Run, DormantState) && BFSmokeTestPause::IsPauseClosed(*Run);
	}));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The pause under the black of the retry"), TEXT("Open Cancel"));

	// Q-029: the run goes on between the killing blow and the victory banner. The pause stops the wait, and the restart from it drops
	// the wait: the next victory waits its whole delay again.
	AddStep(Run, [this, Run, Pause]()
	{
		ABFBossCharacter* Dragon = Run->Dragon.Get();
		if (!TestNotNull(TEXT("The dragon is there before the pause in the wait for the victory banner"), Dragon))
		{
			return false;
		}
		Run->ResultSounds.Reset();
		Pause->Frame = GFrameCounter;
		SetHP(*Dragon->GetAbilitySystemComponent(), 0.f);
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("a few frames of the wait for the victory banner"), StateTimeout, [Pause]()
	{
		return GFrameCounter >= Pause->Frame + BFSmokeTestPause::RefusedFrames;
	}));
	AddStep(Run, [this, Run]()
	{
		return TestTrue(TEXT("The victory waits with no banner on screen"), FindHUD(*Run)->GetResultPhase() == EBFResultPhase::Victory && !IsBannerOnScreen(*Run));
	});
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("in the wait for the victory banner")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the pause menu opens in the wait for the victory banner"), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseMenuReady(*Run); }));
	TSharedRef<float> WaitedBeforePause = MakeShared<float>(0.f);
	AddStep(Run, [Run, Pause, WaitedBeforePause]()
	{
		*WaitedBeforePause = FindHUD(*Run)->GetResultPhaseSeconds();
		Pause->Frame = GFrameCounter;
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("a few frames paused in the wait for the victory banner"), StateTimeout, [Pause]()
	{
		return GFrameCounter >= Pause->Frame + BFSmokeTestPause::RefusedFrames;
	}));
	AddStep(Run, [this, Run, WaitedBeforePause]()
	{
		TestEqual(TEXT("The pause stops the wait for the victory banner"), FindHUD(*Run)->GetResultPhaseSeconds(), *WaitedBeforePause);
		return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("to go on with the wait for the victory banner"));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the pause menu closes and the wait for the victory banner goes on"), StateTimeout, [Run, WaitedBeforePause]()
	{
		return BFSmokeTestPause::IsPauseClosed(*Run) && FindHUD(*Run)->GetResultPhaseSeconds() > *WaitedBeforePause;
	}));
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("to restart in the wait for the victory banner")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the pause menu opens for the restart in the wait for the victory banner"), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseMenuReady(*Run); }));
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, EKeys::Down, TEXT("to the restart button in the wait for the victory banner")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the focus is on the restart button in the wait for the victory banner"), StateTimeout, [Run]()
	{
		return BFSmokeTestPause::IsPauseMenuReady(*Run, &UBFPauseMenuWidget::GetRestartButton);
	}));
	TSharedRef<int32> RetriesBeforeWaitRestart = MakeShared<int32>(-1);
	AddStep(Run, [this, Run, RetriesBeforeWaitRestart]()
	{
		*RetriesBeforeWaitRestart = RetryCount(*Run);
		return BFSmokeTestPause::Press(*this, *Run, EKeys::Enter, TEXT("on the restart button in the wait for the victory banner"));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the restart in the wait for the victory banner starts"), RetryTimeout, [Run, RetriesBeforeWaitRestart]()
	{
		return RetryCount(*Run) == *RetriesBeforeWaitRestart + 1;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the dragon sleeps in Dormant after the restart in the wait for the victory banner"), StateTimeout, [Run]()
	{
		return IsDragonIn(*Run, DormantState) && BFSmokeTestPause::IsPauseClosed(*Run);
	}));
	AddStep(Run, [this, Run]()
	{
		const ABFHUD* HUD = FindHUD(*Run);
		return TestTrue(TEXT("The restart in the wait for the victory banner leaves no result"), HUD && HUD->GetResultPhase() == EBFResultPhase::None);
	});
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The pause and the restart in the wait for the victory banner"), TEXT("Open Cancel Open Move Confirm"));
	BFSmokeTestResultSound::AddCheck(*this, Run, TEXT("The restart in the wait for the victory banner"), {});

	// Q-006: the dragon dies again, and the result menu's title button, reached with the arrow key and pressed with Enter, opens the
	// Title map. Its band takes long to fade in, so that the clicks fall in the fade-in on a slow frame too (TL-51).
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
		if (UBFResultSettings* Short = ShortenResults(*this, *Run))
		{
			Short->PromptFadeInSeconds = 2.f;
		}
		Run->BlackoutWhenMenuOpened = -1.f;
		Run->DragonKilledAt = FPlatformTime::Seconds();
		Run->VictoryStartWorldSeconds = Run->World->GetTimeSeconds();
		SetHP(*Dragon->GetAbilitySystemComponent(), 0.f);
		const UBFFightFlowSubsystem* Flow = FindFlow(*Run);
		return TestTrue(TEXT("The fight flow knows the boss is defeated again"), Flow && Flow->IsBossDefeated());
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the second victory banner is on screen"), VictoryBannerTimeout, [Run]()
	{
		return IsVictoryBannerOnScreen(*Run);
	}));
	AddStep(Run, [this, Run]()
	{
		const double Waited = Run->World->GetTimeSeconds() - Run->VictoryStartWorldSeconds;
		const ABFHUD* HUD = FindHUD(*Run);
		const float Delay = HUD && HUD->ResultSettings ? HUD->ResultSettings->VictoryBanner.DelaySeconds : 0.f;
		return TestTrue(FString::Printf(TEXT("After the restart in the wait, the next victory banner waits its whole delay (%.2f s of %.2f s)"), Waited, Delay), Delay > 0.f && Waited >= Delay);
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the second victory banner leaves the screen"), StateTimeout, [Run]() { return !IsBannerOnScreen(*Run); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the result menu opens again"), StateTimeout, [Run]()
	{
		const UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		const ABFHUD* HUD = FindHUD(*Run);
		if (!Menu || !Menu->IsActivated() || !HUD || !HUD->GetResultMenu())
		{
			return false;
		}
		Run->BlackoutWhenMenuOpened = HUD->GetResultMenu()->GetBlackoutOpacity();
		return true;
	}));
	// Q-021 review: while the band fades in, the d-pad, Enter and a click on either button go through to nothing.
	TSharedRef<FResultMenuEarlyInput> EarlyClicks = MakeShared<FResultMenuEarlyInput>();
	AddStep(Run, [this, Run, EarlyClicks]() { return WatchResultButtons(*this, *Run, EarlyClicks) && CheckResultMenuWaits(*this, *Run, TEXT("In the second blackout")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the result menu's band starts to fade in again"), StateTimeout, [Run]() { return IsResultBandComing(*Run); }));
	AddStep(Run, [this, Run]()
	{
		const UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		const UBFTextButton* Retry = Menu ? Menu->GetRetryButton() : nullptr;
		const UBFTextButton* Title = Menu ? Menu->GetTitleButton() : nullptr;
		APlayerController* Controller = FindController(*Run);
		if (!TestNotNull(TEXT("The result menu has its retry button to click in the fade-in"), Retry) || !TestNotNull(TEXT("The result menu has its title button to click in the fade-in"), Title)
			|| !TestNotNull(TEXT("The fight has a player controller for the clicks in the fade-in"), Controller))
		{
			return false;
		}
		bool bOk = CheckResultMenuWaits(*this, *Run, TEXT("While the band fades in again"));
		for (const FKey& Key : { EKeys::Gamepad_DPad_Right, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom })
		{
			PressKey(*Controller, Key);
		}
		bOk &= CheckResultMenuWaits(*this, *Run, TEXT("After the presses in the fade-in"));
		ClickWidget(*Controller, *Retry);
		ClickWidget(*Controller, *Title);
		bOk &= CheckResultMenuWaits(*this, *Run, TEXT("After the clicks in the fade-in"));
		// Q-022: nor does the mouse select a button yet, and a focus that moves is not brought to one. The cursor then rests on the title
		// button while the menu opens its choice.
		BFSmokeTestMenu::MoveMouse(*Run, BFSmokeTestMenu::EmptySpotOf(*Run));
		BFSmokeTestMenu::ClickMouse(*Run, EKeys::LeftMouseButton);
		BFSmokeTestMenu::MoveMouse(*Run, BFSmokeTestMenu::SpotOn(*Title));
		FSlateApplication::Get().ClearUserFocus(Controller->GetLocalPlayer()->GetSlateUser()->GetUserIndex(), EFocusCause::Cleared);
		BFSmokeTestMenu::FocusViewport(*Run);
		return bOk;
	});
	BFSmokeTestMenu::Settle(*this, Run, TEXT("the mouse and the focus moved in the fade-in"));
	AddStep(Run, [this, Run]() { return CheckResultMenuWaits(*this, *Run, TEXT("After the mouse and the focus moved in the fade-in")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the result menu opens again and focuses its retry button"), StateTimeout, [Run]()
	{
		const UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		return Menu && Menu->IsActivated() && InputModeName(*Run) == TEXT("Menu") && HasFocus(Menu->GetRetryButton(), FindController(*Run));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the result menu's band shows again after the blackout"), StateTimeout, [Run]() { return IsResultPromptShown(*Run); }));
	AddStep(Run, [this, Run]() { return CheckResultMenuScreen(*this, *Run, TEXT("After the second victory")); });
	BFSmokeTestMenu::Settle(*this, Run, TEXT("the result menu opened its choice under the cursor"));
	AddStep(Run, [this, Run]()
	{
		const UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		const bool bUnderCursor = TestTrue(TEXT("The result menu opened its choice with the title button under the cursor"), Menu && Menu->GetTitleButton()->IsHovered());
		return BFSmokeTestMenu::CheckSelected(*this, *Run, Menu, Menu ? Menu->GetRetryButton() : nullptr, TEXT("On the result menu opened under the cursor")) && bUnderCursor;
	});
	AddStep(Run, [this, Run, EarlyClicks]() { return CheckResultMenuIgnoredEarlyInput(*this, *Run, *EarlyClicks, TEXT("After the second victory")); });
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The result menu opens again, with the inputs in its fade-in"), TEXT("Open"));
	// Q-021: the pad's d-pad moves between the two buttons.
	AddStep(Run, [this, Run]()
	{
		APlayerController* Controller = FindController(*Run);
		if (!TestNotNull(TEXT("The fight has a player controller for the d-pad on the result menu"), Controller))
		{
			return false;
		}
		PressKey(*Controller, EKeys::Gamepad_DPad_Right);
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the d-pad right moves the focus to the title button"), StateTimeout, [Run]()
	{
		const UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		return Menu && HasFocus(Menu->GetTitleButton(), FindController(*Run));
	}));
	AddStep(Run, [this, Run]()
	{
		APlayerController* Controller = FindController(*Run);
		if (!TestNotNull(TEXT("The fight has a player controller for the d-pad left on the result menu"), Controller))
		{
			return false;
		}
		PressKey(*Controller, EKeys::Gamepad_DPad_Left);
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the d-pad left moves the focus back to the retry button"), StateTimeout, [Run]()
	{
		const UBFResultMenuWidget* Menu = FindResultMenu(*Run);
		return Menu && HasFocus(Menu->GetRetryButton(), FindController(*Run));
	}));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The d-pad goes to the result menu's title button and back"), TEXT("Move Move"));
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
	BFSmokeTestPause::AddPressesBeforeMapLoad(*this, Run, ArenaMap, false, TEXT("After the result menu's title button"));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the title button opens the Title map"), TravelTimeout, []() { return FindStartedPIEWorld(TitleMap) != nullptr; }));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The result menu's title button chosen"), TEXT("Move Confirm"));
	BFSmokeTestResultSound::AddCheckAroundMenu(*this, Run, TEXT("The second victory and the result menu's title button"), { BFSmokeTestResultSound::PlayVictory, BFSmokeTestResultSound::MapLoad });
	AddStep(Run, [this, Run]() { return BFSmokeTestTitle::CheckTitle(*this, *Run, TEXT("Back at the title")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the title screen takes the input and focuses its start button again"), StateTimeout, [Run]()
	{
		return BFSmokeTestTitle::IsTitleScreenReady(*Run);
	}));

	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The title screen shows again"), TEXT(""));
	BFSmokeTestMusic::AddTitleWait(*this, Run, TEXT("the title music plays again"));
	// Q-007: the Menu button does nothing on the Title map, which has no game HUD to take it.
	AddStep(Run, [this, Run, Pause]()
	{
		Pause->Frame = GFrameCounter;
		return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("on the title screen"));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("a few frames after the Menu button on the title screen"), StateTimeout, [Pause]()
	{
		return GFrameCounter >= Pause->Frame + BFSmokeTestPause::RefusedFrames;
	}));
	AddStep(Run, [this, Run]()
	{
		UWorld* World = Run->World.Get();
		const UBFMenuLayer* Layer = ABFHUD::FindMenuLayer(FindController(*Run));
		TArray<UUserWidget*> PauseMenus;
		if (World)
		{
			UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, PauseMenus, UBFPauseMenuWidget::StaticClass(), false);
		}
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke pause refused on the title screen paused=%d menus=%d pause_menus=%d input=%s"), World && World->IsPaused() ? 1 : 0,
			Layer ? Layer->GetMenuCount() : -1, PauseMenus.Num(), *InputModeName(*Run));
		const bool bPaused = TestFalse(TEXT("On the title screen: the world is not paused"), World && World->IsPaused());
		const bool bNone = TestEqual(TEXT("On the title screen: pause menus in the world"), PauseMenus.Num(), 0);
		const bool bMenus = TestEqual(TEXT("On the title screen: menus on the menu layer"), Layer ? Layer->GetMenuCount() : -1, 1);
		const bool bReady = TestTrue(TEXT("On the title screen: the title screen keeps the input and the focus on its start button"), BFSmokeTestTitle::IsTitleScreenReady(*Run));
		return bPaused && bNone && bMenus && bReady;
	});

	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The Menu button on the title screen"), TEXT(""));
	// Q-006: the quit button, reached with the arrow key and pressed with Enter, asks to quit. The test takes the request in place of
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
			Run->QuitRequestFrame = GFrameCounter;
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
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The quit button chosen"), TEXT("Move Confirm"));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the title stays up a moment after the quit request"), StateTimeout, [Run]()
	{
		return GFrameCounter >= Run->QuitRequestFrame + BFSmokeTestPause::RefusedFrames;
	}));
	AddStep(Run, [this, Run]()
	{
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke after quit request requests=%d world=%s"), Run->QuitRequests, *GetNameSafe(FindPIEWorld()));
		const bool bOnce = TestEqual(TEXT("The quit button asked to quit once"), Run->QuitRequests, 1);
		const bool bStill = TestTrue(TEXT("PIE still runs the Title map after the request"), FindStartedPIEWorld(TitleMap) == Run->World.Get());
		return bOnce && bStill;
	});

	// Q-007: once more into the fight, and the pause menu's title button, reached with the down arrow and pressed with Enter, opens
	// the Title map the way the result menu's title button does.
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, EKeys::Up, TEXT("to the start button")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the up arrow moves the focus back to the start button"), StateTimeout, [Run]()
	{
		return BFSmokeTestTitle::IsTitleScreenReady(*Run);
	}));
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, EKeys::Enter, TEXT("on the start button")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the start button opens the Arena map again"), TravelTimeout, []()
	{
		const UWorld* World = FindStartedPIEWorld(ArenaMap);
		return World && Cast<ABFPlayerCharacter>(World->GetFirstPlayerController()->GetPawn()) != nullptr;
	}));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The start button chosen again"), TEXT("Move Confirm"));
	AddStep(Run, [this, Run]()
	{
		UWorld* World = FindPIEWorld();
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		ABFPlayerCharacter* Player = Controller ? Cast<ABFPlayerCharacter>(Controller->GetPawn()) : nullptr;
		ABFHUD* HUD = Controller ? Cast<ABFHUD>(Controller->GetHUD()) : nullptr;
		TActorIterator<ABFBossCharacter> Dragon(World);
		if (!TestNotNull(TEXT("Back in the Arena: the player character is there"), Player) || !TestNotNull(TEXT("Back in the Arena: the game HUD is there"), HUD)
			|| !TestTrue(TEXT("Back in the Arena: the dragon is there"), static_cast<bool>(Dragon)))
		{
			return false;
		}
		Run->World = World;
		Run->Player = Player;
		Run->Dragon = *Dragon;
		// Only the delay is short: the pause has to open while the banner is on screen.
		UBFResultSettings* Early = DuplicateObject<UBFResultSettings>(&ResultSettingsAsset(), GetTransientPackage());
		Early->VictoryBanner.DelaySeconds = 0.1f;
		HUD->ResultSettings = Early;
		return FocusViewportAndReactivateLayer(*this, *World, HUD->GetMenuLayer());
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the game has the input back in the Arena"), StateTimeout, [Run]() { return InputModeName(*Run) == TEXT("Game"); }));
	// Q-024: the pause opens under the victory banner, so the title button below is chosen while the victory sound plays.
	AddStep(Run, [this, Run]()
	{
		ABFBossCharacter* Dragon = Run->Dragon.Get();
		if (!TestNotNull(TEXT("The dragon is there for the victory before the pause menu's title button"), Dragon))
		{
			return false;
		}
		Run->ResultSounds.Reset();
		SetHP(*Dragon->GetAbilitySystemComponent(), 0.f);
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the victory banner before the pause menu's title button is on screen"), VictoryBannerTimeout, [Run]()
	{
		return IsVictoryBannerOnScreen(*Run);
	}));
	BFSmokeTestResultSound::AddWaitForSound(*this, Run, TEXT("before the pause menu's title button"), BFSmokeTestResultSound::VictorySound);
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("to choose the title")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the pause menu opens in the new fight"), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseMenuReady(*Run); }));
	AddStep(Run, [this, Run, Pause]()
	{
		const bool bOpen = BFSmokeTestPause::CheckOpen(*this, *Run, *Pause, TEXT("Opened in the new fight"));
		const ABFHUD* HUD = FindHUD(*Run);
		const UBFResultSettings* Settings = HUD ? HUD->ResultSettings.Get() : nullptr;
		TestTrue(TEXT("The pause menu's title button opens the result menu's Title map"), Settings && Settings->TitleMap.ToSoftObjectPath().GetLongPackageName() == TitleMap);
		return BFSmokeTestPause::Press(*this, *Run, EKeys::Down, TEXT("to the restart button")) && bOpen;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the down arrow moves the focus to the restart button in the new fight"), StateTimeout, [Run]()
	{
		return BFSmokeTestPause::IsPauseMenuReady(*Run, &UBFPauseMenuWidget::GetRestartButton);
	}));
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, EKeys::Down, TEXT("to the controls button")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the down arrow moves the focus to the controls button in the new fight"), StateTimeout, [Run]()
	{
		return BFSmokeTestPause::IsPauseMenuReady(*Run, &UBFPauseMenuWidget::GetControlsButton);
	}));
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, EKeys::Down, TEXT("to the title button")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the down arrow moves the focus to the title button"), StateTimeout, [Run]()
	{
		return BFSmokeTestPause::IsPauseMenuReady(*Run, &UBFPauseMenuWidget::GetTitleButton);
	}));
	// The pause key and B go down before the choice and come up while the map waits for the confirm sound.
	AddStep(Run, [this, Run]()
	{
		return BFSmokeTestPause::KeyDown(*this, *Run, BFSmokeTestPause::PauseKey(), false, TEXT("before the title button is chosen"))
			&& BFSmokeTestPause::KeyDown(*this, *Run, BFSmokeTestPause::BackKey(), false, TEXT("before the title button is chosen"));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the title button keeps the focus with the pause key and B held"), StateTimeout, [Run]()
	{
		return BFSmokeTestPause::IsPauseMenuReady(*Run, &UBFPauseMenuWidget::GetTitleButton);
	}));
	// Q-104: the title is chosen while the opening cover still clears. The closing covers the menu too, so the fight must not show through
	// between the two blacks. The pause stops the HUD's tick, which holds the cover otherwise.
	AddStep(Run, [Run]()
	{
		FBFResultBannerTiming Opening;
		Opening.FadeOutSeconds = 2.f;
		FindHUD(*Run)->GetOpeningCover()->Cover(Opening);
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the opening clears under the pause menu"), StateTimeout, [Run]() { return FindHUD(*Run)->GetOpeningCover()->GetRenderOpacity() < 0.9f; }));
	AddStep(Run, [this, Run]()
	{
		if (!BFSmokeTestFire::Begin(*this))
		{
			return false;
		}
		Run->OpeningWhenLeaving = FindHUD(*Run)->GetOpeningCover()->GetRenderOpacity();
		return BFSmokeTestPause::Press(*this, *Run, EKeys::Enter, TEXT("on the title button"));
	});
	AddStep(Run, [this, Run]()
	{
		bool bPassed = TestNotNull(TEXT("The held keys come up before the map load starts"), FindStartedPIEWorld(ArenaMap));
		for (const FKey& Key : { BFSmokeTestPause::PauseKey(), BFSmokeTestPause::BackKey() })
		{
			bPassed = bPassed && BFSmokeTestPause::KeyUp(*this, *Run, Key, TEXT("while the map waits"))
				&& TestTrue(FString::Printf(TEXT("%s let go while the map waits: the pause menu stands and the world is paused"), *Key.ToString()),
					BFSmokeTestPause::IsPauseMenuReady(*Run, &UBFPauseMenuWidget::GetTitleButton) && BFSmokeTestPause::IsWorldPaused(*Run));
		}
		return bPassed;
	});
	BFSmokeTestPause::AddPressesBeforeMapLoad(*this, Run, ArenaMap, true, TEXT("After the pause menu's title button"));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the pause menu's title button opens the Title map"), TravelTimeout, []() { return FindStartedPIEWorld(TitleMap) != nullptr; }));
	AddStep(Run, [this]() { return BFSmokeTestFire::CheckGone(*this, TEXT("After the way to the title")); });
	AddStep(Run, [this, Run]()
	{
		const float Chosen = *Run->OpeningWhenLeaving;
		Run->OpeningWhenLeaving.Reset();
		return TestTrue(FString::Printf(TEXT("The opening clears no further while the screen closes (from %.3f, least %.3f)"), Chosen, Run->LeastOpeningWhileLeaving),
			Chosen > 0.f && Run->LeastOpeningWhileLeaving >= Chosen - UE_KINDA_SMALL_NUMBER);
	});
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The pause menu's title button chosen"), TEXT("Open Move Move Move Confirm"));
	// The sound fades out while the screen closes: it starts to before the load.
	BFSmokeTestResultSound::AddCheck(*this, Run, TEXT("The pause menu's title button under the victory banner"),
		{ BFSmokeTestResultSound::PlayVictory, BFSmokeTestResultSound::FadeVictory(), BFSmokeTestResultSound::MapLoad });
	BFSmokeTestResultSound::AddFadeCheck(*this, Run, TEXT("The pause menu's title button under the victory banner"), BFSmokeTestResultSound::VictorySound);
	AddStep(Run, [this, Run]()
	{
		const bool bTitle = BFSmokeTestTitle::CheckTitle(*this, *Run, TEXT("After the pause menu's title button"));
		const UWorld* World = Run->World.Get();
		return TestFalse(TEXT("After the pause menu's title button: the Title world is not paused"), World && World->IsPaused()) && bTitle;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the title screen takes the input after the pause menu's title button"), StateTimeout, [Run]()
	{
		return BFSmokeTestTitle::IsTitleScreenReady(*Run);
	}));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The title screen shows after the pause menu's title button"), TEXT(""));

	// Q-008: once more into the fight, and this time to the dragon. The map opened from the title has its intro again.
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, EKeys::Enter, TEXT("on the start button for the intro")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the start button opens the Arena map for the intro"), TravelTimeout, []()
	{
		const UWorld* World = FindStartedPIEWorld(ArenaMap);
		return World && Cast<ABFPlayerCharacter>(World->GetFirstPlayerController()->GetPawn()) != nullptr;
	}));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The start button chosen for the intro"), TEXT("Confirm"));
	TSharedRef<BFSmokeTestLeftover::FState> IntroLeftover = MakeShared<BFSmokeTestLeftover::FState>();
	TSharedRef<BFSmokeTestIntro::FState> Intro = MakeShared<BFSmokeTestIntro::FState>();
	AddStep(Run, [this, Run]()
	{
		UWorld* World = FindPIEWorld();
		APlayerController* Controller = World->GetFirstPlayerController();
		const ABFHUD* HUD = Cast<ABFHUD>(Controller->GetHUD());
		TActorIterator<ABFBossCharacter> Dragon(World);
		if (!TestNotNull(TEXT("In the Arena for the intro: the game HUD is there"), HUD) || !TestTrue(TEXT("In the Arena for the intro: the dragon is there"), static_cast<bool>(Dragon)))
		{
			return false;
		}
		Run->World = World;
		Run->Player = Cast<ABFPlayerCharacter>(Controller->GetPawn());
		Run->Dragon = *Dragon;
		return FocusViewportAndReactivateLayer(*this, *World, HUD->GetMenuLayer());
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the game has the input in the Arena for the intro"), StateTimeout, [Run]() { return InputModeName(*Run) == TEXT("Game"); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the dragon sleeps before the intro"), StateTimeout, [Run]() { return IsDragonIn(*Run, DormantState); }));
	// The switch to the pad turns the look, so it comes before the lock-on, as before the pause restart.
	AddStep(Run, [this, Run, Intro]()
	{
		Intro->Frame = GFrameCounter;
		const float StartDistance = FVector::Dist2D(Run->PlayerStartLocation, Run->DragonStartLocation);
		const float AwakenDistance = Run->Dragon->GetCombat()->GetSettings()->AwakenDistance;
		TestTrue(FString::Printf(TEXT("The player starts farther from the dragon (%.0f cm) than it notices him (%.0f cm)"), StartDistance, AwakenDistance), StartDistance > AwakenDistance);
		return TestTrue(TEXT("The map opened from the title waits for its intro"), BFSmokeTestIntro::IsIn(*Run, EBFIntroPhase::Waiting))
			&& BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::UnusedPadKey(), TEXT("to switch to the pad before the intro"));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("two frames after the switch to the pad before the intro"), StateTimeout, [Intro]() { return GFrameCounter >= Intro->Frame + 2; }));
	AddStep(Run, [this, Run, IntroLeftover]()
	{
		return BFSmokeTestLeftover::StartHolding(*this, *Run, *IntroLeftover, BFSmokeTestLeftover::EButtons::Keys);
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the held dodge key sprints before the intro"), BFSmokeTestLeftover::HoldTimeout, [Run]()
	{
		return BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Sprint);
	}));
	AddStep(Run, [this, Run, IntroLeftover]() { return BFSmokeTestLeftover::HoldGuard(*this, *Run, *IntroLeftover); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the player locks on to the target before the intro"), BFSmokeTestLeftover::LockOnTimeout, [Run, IntroLeftover]()
	{
		return BFSmokeTestLeftover::TryLockOn(*Run, *IntroLeftover) && BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Guard);
	}));
	AddStep(Run, [this, Run, Intro, IntroLeftover]()
	{
		Intro->GameView = FindController(*Run)->GetViewTarget();
		// The target goes along, beside the way to the dragon, so that a look that turned to it would show.
		const FVector Offset = IntroLeftover->LockOnTarget->GetActorLocation() - Run->Player->GetActorLocation();
		BFSmokeTestIntro::BringNear(*Run);
		IntroLeftover->LockOnTarget->SetActorLocation(Run->Player->GetActorLocation() + Offset.RotateAngleAxis(60.f, FVector::UpVector));
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the screen darkens near the dragon"), StateTimeout, [Run, Intro]()
	{
		if (!BFSmokeTestIntro::IsIn(*Run, EBFIntroPhase::FadingOut))
		{
			return false;
		}
		Intro->ControlYaw = static_cast<float>(FindController(*Run)->GetControlRotation().Yaw);
		Intro->Frame = GFrameCounter;
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("two frames of the darkening"), StateTimeout, [Intro]() { return GFrameCounter >= Intro->Frame + 2; }));
	AddStep(Run, [this, Run, Intro]()
	{
		BFSmokeTestIntro::CheckHeld(*this, *Run, *Intro, TEXT("While the screen darkens"));
		const UBFIntroSkipWidget* Skip = FindHUD(*Run)->GetIntroSkipWidget();
		return TestTrue(TEXT("The skip line shows the pad's button on its picture"), Skip && Skip->IsVisible() && Skip->ShowsPicture());
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the take shows the sleeping dragon"), BFSmokeTestIntro::PhaseTimeout, [Run]()
	{
		const UBFIntroSubsystem* Subsystem = BFSmokeTestIntro::Find(*Run);
		return Subsystem && Subsystem->GetPhase() == EBFIntroPhase::Playing && Subsystem->GetDarkness() <= 0.f;
	}));
	// No other button skips.
	AddStep(Run, [this, Run, Intro]()
	{
		BFSmokeTestIntro::CheckHeld(*this, *Run, *Intro, TEXT("In the take"));
		bool bPassed = TestTrue(TEXT("The take's camera shows, not the game's"), FindController(*Run)->GetViewTarget() != Intro->GameView.Get());
		for (const FKey& Key : { EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_RightShoulder, EKeys::Gamepad_RightThumbstick, EKeys::Enter, EKeys::SpaceBar })
		{
			bPassed &= BFSmokeTestPause::Press(*this, *Run, Key, TEXT("in the take"));
		}
		Intro->Frame = GFrameCounter;
		return bPassed;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("a few frames after the other buttons in the take"), StateTimeout, [Intro]() { return GFrameCounter >= Intro->Frame + BFSmokeTestPause::RefusedFrames; }));
	AddStep(Run, [this, Run, Intro]()
	{
		BFSmokeTestIntro::CheckHeld(*this, *Run, *Intro, TEXT("After the other buttons"));
		TestTrue(TEXT("No other button skips the take"), BFSmokeTestIntro::IsIn(*Run, EBFIntroPhase::Playing));
		return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("to skip the intro"));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the pause button skips the intro to its black screen"), StateTimeout, [Run]() { return BFSmokeTestIntro::IsIn(*Run, EBFIntroPhase::Black); }));
	AddStep(Run, [this, Run, Intro]()
	{
		BFSmokeTestIntro::CheckHeld(*this, *Run, *Intro, TEXT("Behind the black screen"));
		const UBFIntroSkipWidget* Skip = FindHUD(*Run)->GetIntroSkipWidget();
		TestFalse(TEXT("The skip line is gone"), Skip && Skip->IsVisible());
		TestTrue(TEXT("Behind the black screen the game camera is back"), FindController(*Run)->GetViewTarget() == Intro->GameView.Get());
		return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("behind the black screen"));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the fight lights up"), StateTimeout, [Run, Intro]()
	{
		Intro->bMusicBehindBlack |= BFSmokeTestIntro::IsIn(*Run, EBFIntroPhase::Black) && !BFSmokeTestMusic::IsCue(*Run, EBFMusicCue::None);
		return BFSmokeTestIntro::IsIn(*Run, EBFIntroPhase::FadingIn);
	}));
	// The fight as it lights up.
	AddStep(Run, [this, Run, Intro, IntroLeftover]()
	{
		TestFalse(TEXT("The battle music waits for the fight to light up"), Intro->bMusicBehindBlack);
		const ABFHUD* HUD = FindHUD(*Run);
		const ABFPlayerController* Controller = Cast<ABFPlayerController>(FindController(*Run));
		UE_LOG(LogBossFight, Log, TEXT("BFSmoke intro the fight lights up %s"), *BFSmokeTestIntro::Describe(*Run));
		TestTrue(TEXT("As the fight lights up the dragon finishes its awakening"), IsDragonIn(*Run, TEXT("Awaken")));
		TestTrue(TEXT("As the fight lights up the HUD is back"), HUD && HUD->GetPlayerHUDWidget()->IsVisible() && !HUD->IsPlayerHUDHidden());
		TestTrue(TEXT("As the fight lights up the guard and dodge buttons held through it are kept inert"), Controller && Controller->IsKeyKeptInert(IntroLeftover->GuardKey)
			&& Controller->IsKeyKeptInert(IntroLeftover->DodgeKey));
		return TestTrue(TEXT("The player is still locked on after the intro"), Run->Player->GetLockOn()->IsLockedOn());
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the stick held through the intro moves the player"), StateTimeout, [Run]() { return !Run->Player->GetMoveInput().IsZero(); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the intro is over"), StateTimeout, [Run]() { return BFSmokeTestIntro::IsIn(*Run, EBFIntroPhase::Done); }));
	AddStep(Run, [this, Run, IntroLeftover]()
	{
		const bool bInert = TestFalse(TEXT("After the intro the held guard and dodge buttons do nothing"), BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Guard)
			|| BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Sprint) || BFSmokeTestLeftover::Has(*Run, BFGameplayTags::State_Dodge));
		const bool bPaused = TestFalse(TEXT("The pause button pressed behind the black screen opened nothing"), FindHUD(*Run)->IsPauseMenuOpen());
		return BFSmokeTestLeftover::ReleaseAll(*this, *Run, *IntroLeftover) && bInert && bPaused;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the boss bar comes in with the fight"), StateTimeout, [Run]()
	{
		const ABFHUD* HUD = FindHUD(*Run);
		return HUD && HUD->GetBossHealthBar()->GetOpacity() >= 1.f;
	}));
	BFSmokeTestMusic::AddWait(*this, Run, TEXT("the battle music plays in the fight"), EBFMusicCue::Play);
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("in the fight after the intro")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the pause button opens the pause menu again after the intro"), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseMenuReady(*Run); }));
	BFSmokeTestMusic::AddWait(*this, Run, TEXT("the battle music goes on under the pause menu"), EBFMusicCue::PlayPaused);
	AddStep(Run, [this, Run]() { return BFSmokeTestPause::Press(*this, *Run, BFSmokeTestPause::PauseKey(), TEXT("to close the menu after the intro")); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the pause menu after the intro closes"), StateTimeout, [Run]() { return BFSmokeTestPause::IsPauseClosed(*Run); }));
	BFSmokeTestMenu::AddSoundCheck(*this, Run, TEXT("The intro, then the pause menu opened and closed"), TEXT("Open Cancel"));
	// PIE ends below in the middle of an intro. The dragon is asked to wait for one more, as in a map just opened.
	AddStep(Run, [this, Run, IntroLeftover]()
	{
		if (AActor* Target = IntroLeftover->LockOnTarget.Get())
		{
			Target->Destroy();
		}
		Run->World->GetSubsystem<UBFFightFlowSubsystem>()->StartRetry();
		return TestTrue(TEXT("The dragon waits for one more intro"), BFSmokeTestIntro::Find(*Run)->Arm(*Run->Dragon));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the dragon sleeps before the last intro"), StateTimeout, [Run]() { return IsDragonIn(*Run, DormantState); }));
	BFSmokeTestMusic::AddWait(*this, Run, TEXT("the retry ends the battle music"), EBFMusicCue::None);
	AddStep(Run, [Run]()
	{
		BFSmokeTestIntro::BringNear(*Run);
		return true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("the last intro plays"), BFSmokeTestIntro::PhaseTimeout, [Run]()
	{
		const UBFIntroSubsystem* Subsystem = BFSmokeTestIntro::Find(*Run);
		return Subsystem && Subsystem->GetPhase() == EBFIntroPhase::Playing && Subsystem->GetDarkness() <= 0.f;
	}));

	// The skip line follows the device. The first intro held pad buttons down, which kept the pad in use.
	AddStep(Run, [this, Run, Intro]()
	{
		const UBFIntroSkipWidget* Skip = FindHUD(*Run)->GetIntroSkipWidget();
		TestTrue(TEXT("After a pad button the skip line shows the pad's button"), Skip && Skip->IsVisible() && Skip->ShowsPicture());
		Intro->Frame = GFrameCounter;
		return BFSmokeTestPause::Press(*this, *Run, EKeys::SpaceBar, TEXT("to switch to the keyboard in the take"));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitFor(*this, Run, TEXT("a few frames after the switch to the keyboard in the take"), StateTimeout, [Intro]() { return GFrameCounter >= Intro->Frame + BFSmokeTestPause::RefusedFrames; }));
	AddStep(Run, [this, Run]()
	{
		const UBFIntroSkipWidget* Skip = FindHUD(*Run)->GetIntroSkipWidget();
		TestTrue(TEXT("After a keyboard key the skip line writes the keyboard's key"), Skip && Skip->IsVisible() && !Skip->ShowsPicture());
		TestEqual(TEXT("The keyboard's skip key"), Skip ? Skip->GetKeyLabel().ToString() : FString(), FString(TEXT("Esc")));
		return TestTrue(TEXT("The run ends in the middle of the intro"), BFSmokeTestIntro::IsIn(*Run, EBFIntroPhase::Playing)) && BFSmokeTestFire::Begin(*this);
	});

	// Q-023: a map load holds the audio updates back, so a load that starts in the frame of the choice delays its sound until it ends.
	AddStep(Run, [this, Run]()
	{
		bool bPassed = TestEqual(TEXT("The menus opened a map for each start button and each title button"), Run->SoundToMapLoadSeconds.Num(), 5);
		for (const double Seconds : Run->SoundToMapLoadSeconds)
		{
			UE_LOG(LogBossFight, Log, TEXT("BFSmoke map load %.3f s after the confirm sound"), Seconds);
			bPassed &= TestTrue(FString::Printf(TEXT("The map load leaves the confirm sound time to start (%.3f s)"), Seconds), Seconds >= MinSoundToMapLoadSeconds);
		}
		for (int32 Index = 0; Index < Run->BlackAtMapLoad.Num(); ++Index)
		{
			bPassed &= TestTrue(FString::Printf(TEXT("Map load %d starts on a screen that was drawn black"), Index + 1), Run->BlackAtMapLoad[Index]);
		}
		return bPassed;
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
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		BFSmokeTestFire::CheckGone(*this, TEXT("After PIE"));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Run, SkipHeadlessDrawingBefore, PinHandle, ResultSoundPlayedHandle, ResultSoundFadingHandle, SoundHandle, MapLoadHandle]()
	{
		ReleaseCursor(PinHandle);
		ABFHUD::OnResultSoundPlayed.Remove(ResultSoundPlayedHandle);
		ABFHUD::OnResultSoundFading.Remove(ResultSoundFadingHandle);
		UBFMenuScreenWidget::OnMenuSound.Remove(SoundHandle);
		FCoreUObjectDelegates::PreLoadMap.Remove(MapLoadHandle);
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
