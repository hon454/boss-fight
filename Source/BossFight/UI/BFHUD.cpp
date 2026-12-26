#include "UI/BFHUD.h"

#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "BossFight.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossCombatSettings.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFLockOnComponent.h"
#include "CommonInputSubsystem.h"
#include "Components/AudioComponent.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Input/BFInputConfig.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "MVVMSubsystem.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Player/BFFightFlowSubsystem.h"
#include "Player/BFIntroSubsystem.h"
#include "Player/BFPlayerController.h"
#include "Sound/SoundBase.h"
#include "UI/BFBossHealthBarSettings.h"
#include "UI/BFBossHealthBarViewModel.h"
#include "UI/BFControlsGuideRules.h"
#include "UI/BFControlsGuideWidget.h"
#include "UI/BFFlaskViewModel.h"
#include "UI/BFHealthBarViewModel.h"
#include "UI/BFIntroSkipWidget.h"
#include "UI/BFLockOnReticleViewModel.h"
#include "UI/BFMenuLayer.h"
#include "UI/BFMenuSoundSettings.h"
#include "UI/BFBlackCoverWidget.h"
#include "UI/BFPauseMenuSettings.h"
#include "UI/BFPauseMenuViewModel.h"
#include "UI/BFPauseMenuWidget.h"
#include "UI/BFPauseRules.h"
#include "UI/BFResultBannerRules.h"
#include "UI/BFResultBannerViewModel.h"
#include "UI/BFResultMenuViewModel.h"
#include "UI/BFResultMenuWidget.h"
#include "UI/BFResultSettings.h"
#include "UI/BFStaminaBarViewModel.h"
#include "View/MVVMView.h"

namespace BFHUDData
{
	constexpr int32 PlayerHUDZOrder = 0;
	constexpr int32 IntroSkipZOrder = 5;
	constexpr int32 ResultBannerZOrder = 10;
	constexpr int32 OpeningCoverZOrder = 15;
}

FBFOnResultSound ABFHUD::OnResultSoundPlayed;
FBFOnResultSound ABFHUD::OnResultSoundFading;

ABFHUD::ABFHUD()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
}

void ABFHUD::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* PlayerController = GetOwningPlayerController();
	if (!PlayerController)
	{
		return;
	}
	CreateResultScreen(*PlayerController);
	CreatePauseMenu();
	OpeningCover = CreateWidget<UBFBlackCoverWidget>(PlayerController, UBFBlackCoverWidget::StaticClass());
	OpeningCover->AddToViewport(BFHUDData::OpeningCoverZOrder);
	CoverOpening();
	if (IntroSkipWidgetClass)
	{
		IntroSkipWidget = CreateWidget<UBFIntroSkipWidget>(PlayerController, IntroSkipWidgetClass);
		IntroSkipWidget->SetVisibility(ESlateVisibility::Collapsed);
		IntroSkipWidget->AddToViewport(BFHUDData::IntroSkipZOrder);
	}
	if (!PlayerHUDWidgetClass)
	{
		return;
	}
	PlayerHealthBar = NewObject<UBFHealthBarViewModel>(this);
	PlayerStaminaBar = NewObject<UBFStaminaBarViewModel>(this);
	PlayerFlask = NewObject<UBFFlaskViewModel>(this);
	LockOnReticle = NewObject<UBFLockOnReticleViewModel>(this);
	LockOnReticle->Initialize(LockOnReticleSettings);
	BossHealthBar = NewObject<UBFBossHealthBarViewModel>(this);
	PlayerHUDWidget = CreateWidget<UUserWidget>(PlayerController, PlayerHUDWidgetClass);
	if (!PlayerHUDWidget)
	{
		return;
	}
	UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(PlayerHUDWidget);
	const bool bSet = View && View->SetViewModelByClass(PlayerHealthBar);
	const bool bStaminaSet = View && View->SetViewModelByClass(PlayerStaminaBar);
	const bool bFlaskSet = View && View->SetViewModelByClass(PlayerFlask);
	const bool bReticleSet = View && View->SetViewModelByClass(LockOnReticle);
	const bool bBossSet = View && View->SetViewModelByClass(BossHealthBar);
	PlayerHUDWidget->AddToViewport(BFHUDData::PlayerHUDZOrder);
	UE_LOG(LogBossFight, Log, TEXT("BFHUD created widget=%s view=%s viewmodel_set=%d stamina_set=%d flask_set=%d reticle_set=%d boss_set=%d"), *GetNameSafe(PlayerHUDWidget), *GetNameSafe(View), bSet ? 1 : 0,
		bStaminaSet ? 1 : 0, bFlaskSet ? 1 : 0, bReticleSet ? 1 : 0, bBossSet ? 1 : 0);
	BindToPawn(PlayerController->GetPawn());
}

void ABFHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// The sound outlives its map, so it fades out over a map change, where the engine destroys the HUD first (the reason is Destroyed, not
	// LevelTransition). The end of the game cuts it.
	const bool bGameEnds = EndPlayReason == EEndPlayReason::EndPlayInEditor || EndPlayReason == EEndPlayReason::Quit;
	if (!bGameEnds)
	{
		FadeOutResultSound();
	}
	else if (IsValid(ResultSound))
	{
		ResultSound->Stop();
	}
	CloseResultMenu();
	BindPlayerDeath(nullptr);
	if (UBFFightFlowSubsystem* FightFlow = GetWorld()->GetSubsystem<UBFFightFlowSubsystem>())
	{
		FightFlow->OnBossDefeated.RemoveAll(this);
		FightFlow->OnRetryStarted.RemoveAll(this);
	}
	if (PlayerHealthBar)
	{
		PlayerHealthBar->Unbind();
	}
	if (PlayerStaminaBar)
	{
		PlayerStaminaBar->Unbind();
	}
	if (PlayerFlask)
	{
		PlayerFlask->Unbind();
	}
	if (BossHealthBar)
	{
		BossHealthBar->Unbind();
	}
	Super::EndPlay(EndPlayReason);
}

void ABFHUD::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const APlayerController* PlayerController = GetOwningPlayerController();
	APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (Pawn != BoundPawn.Get())
	{
		BindToPawn(Pawn);
	}
	UpdateResult(DeltaSeconds);
	UpdateIntro();
	if (!PlayerHealthBar)
	{
		return;
	}
	PlayerHealthBar->Tick(DeltaSeconds);
	if (PlayerStaminaBar)
	{
		PlayerStaminaBar->Tick(DeltaSeconds);
	}
	if (PlayerController && LockOnReticle)
	{
		UpdateLockOnReticle(*PlayerController, DeltaSeconds);
	}
	if (BossHealthBar)
	{
		UpdateBossHealthBar(DeltaSeconds);
	}
}

void ABFHUD::UpdateBossHealthBar(float DeltaSeconds)
{
	if (!BoundBoss.IsValid())
	{
		TActorIterator<ABFBossCharacter> It(GetWorld());
		ABFBossCharacter* Boss = It ? *It : nullptr;
		if (Boss || BoundBoss.IsStale())
		{
			BindToBoss(Boss);
		}
	}
	const ABFBossCharacter* Boss = BoundBoss.Get();
	const UBFBossCombatComponent* Combat = Boss ? Boss->GetCombat() : nullptr;
	const bool bWasVisible = BossHealthBar->IsVisible();
	BossHealthBar->Tick(DeltaSeconds);
	const UBFFightFlowSubsystem* FightFlow = GetWorld()->GetSubsystem<UBFFightFlowSubsystem>();
	BossHealthBar->AdvancePresence(DeltaSeconds, Boss && FightFlow && FightFlow->HasFightBegun(*Boss), Combat && Combat->IsDead());
	if (bWasVisible != BossHealthBar->IsVisible())
	{
		UE_LOG(LogBossFight, Log, TEXT("BFHUD boss bar visible=%d fill=%.4f delayed=%.4f time=%.3f"), BossHealthBar->IsVisible() ? 1 : 0, BossHealthBar->GetFillPercent(),
			BossHealthBar->GetDelayedFillPercent(), GetWorld()->GetTimeSeconds());
	}
}

void ABFHUD::BindToBoss(ABFBossCharacter* Boss)
{
	BoundBoss = Boss;
	const UBFBossCombatComponent* Combat = Boss ? Boss->GetCombat() : nullptr;
	const UBFBossCombatSettings* CombatSettings = Combat ? Combat->GetSettings() : nullptr;
	BossHealthBar->BindBoss(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss), BossHealthBarSettings, CombatSettings ? CombatSettings->DisplayName : FText::GetEmpty());
	UE_LOG(LogBossFight, Log, TEXT("BFHUD bound boss=%s name=%s fill=%.4f height=%.2f"), *GetNameSafe(Boss), *BossHealthBar->GetBossName().ToString(), BossHealthBar->GetFillPercent(), BossHealthBar->GetBarHeight());
}

void ABFHUD::UpdateLockOnReticle(const APlayerController& PlayerController, float DeltaSeconds)
{
	const UBFLockOnComponent* LockOn = BoundLockOn.Get();
	LockOnReticle->Advance(DeltaSeconds, LockOn ? LockOn->GetPointLocation() : TOptional<FVector>());

	int32 ViewportX = 0;
	int32 ViewportY = 0;
	PlayerController.GetViewportSize(ViewportX, ViewportY);
	FVector2D ScreenPixels;
	const bool bProjected = PlayerController.ProjectWorldLocationToScreen(LockOnReticle->GetPointLocation(), ScreenPixels);
	LockOnReticle->Place(bProjected ? TOptional<FVector2D>(ScreenPixels) : TOptional<FVector2D>(), FVector2D(ViewportX, ViewportY), UWidgetLayoutLibrary::GetViewportScale(this));
}

void ABFHUD::BindToPawn(APawn* Pawn)
{
	BoundPawn = Pawn;
	BoundLockOn = Pawn ? Pawn->FindComponentByClass<UBFLockOnComponent>() : nullptr;
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
	BindPlayerDeath(ASC);
	if (APlayerController* PlayerController = GetOwningPlayerController())
	{
		BindPauseInput(*PlayerController, Pawn);
	}
	if (!PlayerHealthBar)
	{
		return;
	}
	PlayerHealthBar->Bind(ASC, UBFCombatAttributeSet::GetHPAttribute(), UBFCombatAttributeSet::GetMaxHPAttribute(), PlayerHealthBarSettings);
	UE_LOG(LogBossFight, Log, TEXT("BFHUD bound pawn=%s fill=%.4f length=%.2f height=%.2f"), *GetNameSafe(Pawn), PlayerHealthBar->GetFillPercent(), PlayerHealthBar->GetBarLength(),
		PlayerHealthBar->GetBarHeight());
	if (PlayerStaminaBar)
	{
		PlayerStaminaBar->Bind(ASC, UBFPlayerAttributeSet::GetStaminaAttribute(), UBFPlayerAttributeSet::GetMaxStaminaAttribute(), PlayerStaminaBarSettings);
		UE_LOG(LogBossFight, Log, TEXT("BFHUD stamina fill=%.4f length=%.2f height=%.2f"), PlayerStaminaBar->GetFillPercent(), PlayerStaminaBar->GetBarLength(), PlayerStaminaBar->GetBarHeight());
	}
	if (PlayerFlask)
	{
		PlayerFlask->Bind(ASC, UBFPlayerAttributeSet::GetFlaskChargesAttribute(), UBFPlayerAttributeSet::GetMaxFlaskChargesAttribute(), FlaskIconSettings);
		UE_LOG(LogBossFight, Log, TEXT("BFHUD flask charges=%d icon=%s"), PlayerFlask->GetCharges(), *GetNameSafe(PlayerFlask->GetIcon()));
	}
}

void ABFHUD::CreateResultScreen(APlayerController& PlayerController)
{
	ResultBanner = NewObject<UBFResultBannerViewModel>(this);
	ResultMenu = NewObject<UBFResultMenuViewModel>(this);
	ResultMenu->SetPromptText(ResultSettings ? ResultSettings->PromptText : FText::GetEmpty());
	ResultMenu->SetRetryLabel(ResultSettings ? ResultSettings->RetryLabel : FText::GetEmpty());
	ResultMenu->SetTitleLabel(ResultSettings ? ResultSettings->TitleLabel : FText::GetEmpty());
	ResultMenu->OnRetryRequested.AddUObject(this, &ThisClass::HandleRetryRequested);
	ResultMenu->OnTitleRequested.AddUObject(this, &ThisClass::HandleTitleRequested);
	if (ResultBannerWidgetClass)
	{
		ResultBannerWidget = CreateWidget<UUserWidget>(&PlayerController, ResultBannerWidgetClass);
	}
	UMVVMView* View = ResultBannerWidget ? UMVVMSubsystem::GetViewFromUserWidget(ResultBannerWidget) : nullptr;
	const bool bSet = View && View->SetViewModelByClass(ResultBanner);
	if (ResultBannerWidget)
	{
		ResultBannerWidget->AddToViewport(BFHUDData::ResultBannerZOrder);
	}
	if (UBFFightFlowSubsystem* FightFlow = GetWorld()->GetSubsystem<UBFFightFlowSubsystem>())
	{
		FightFlow->OnBossDefeated.AddUObject(this, &ThisClass::HandleBossDefeated);
		FightFlow->OnRetryStarted.AddUObject(this, &ThisClass::HandleRetryStarted);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFHUD result banner widget=%s viewmodel_set=%d menu_class=%s settings=%s"), *GetNameSafe(ResultBannerWidget), bSet ? 1 : 0,
		*GetNameSafe(ResultMenuClass.Get()), *GetNameSafe(ResultSettings));
}

void ABFHUD::BindPlayerDeath(UAbilitySystemComponent* ASC)
{
	if (UAbilitySystemComponent* Old = DeathWatchedASC.Get())
	{
		Old->RegisterGameplayTagEvent(BFGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved).Remove(DeathWatchHandle);
	}
	DeathWatchedASC = ASC;
	DeathWatchHandle.Reset();
	if (ASC)
	{
		DeathWatchHandle = ASC->RegisterGameplayTagEvent(BFGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved)
			.AddUObject(this, &ThisClass::HandlePlayerDeadTagChanged);
	}
}

void ABFHUD::HandlePlayerDeadTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	if (NewCount > 0)
	{
		StartResult(BFResultBannerRules::GetPhaseAfterPlayerDeath(ResultPhase));
	}
}

void ABFHUD::HandleBossDefeated(ABFBossCharacter& Boss)
{
	const UAbilitySystemComponent* PlayerASC = DeathWatchedASC.Get();
	if (!BFResultBannerRules::ShouldStartVictory(ResultPhase, PlayerASC && PlayerASC->HasMatchingGameplayTag(BFGameplayTags::State_Dead)))
	{
		UE_LOG(LogBossFight, Log, TEXT("BFResult victory skipped: the player is dead boss=%s"), *Boss.GetName());
		return;
	}
	StartResult(EBFResultPhase::Victory);
}

void ABFHUD::CoverOpening()
{
	if (OpeningCover && ResultSettings)
	{
		OpeningCover->Cover(ResultSettings->GetOpeningTiming());
	}
}

// Two blacks would show the game between them: the opening clears while the intro or the way to the title darkens.
void ABFHUD::UpdateOpeningHold()
{
	const UBFIntroSubsystem* Intro = GetIntro();
	if (OpeningCover)
	{
		OpeningCover->SetHeld(IsMapClosing() || (Intro && BFIntroRules::IsDark(Intro->GetPhase())));
	}
}

void ABFHUD::HandleRetryStarted(int32 RetryCount)
{
	CoverOpening();
	if (ResultBanner)
	{
		ResultBanner->Stop();
	}
	FadeOutResultSound();
	if (bPausedByMenu || HideReasons.Has(EBFHUDHideReason::Pause))
	{
		ClosePauseMenu();
	}
	if (UBFMenuLayer* Layer = GetMenuLayer())
	{
		Layer->CloseAllMenus();
	}
	CloseResultMenu();
	UE_LOG(LogBossFight, Log, TEXT("BFResult cleared at retry=%d phase=%d"), RetryCount, static_cast<int32>(ResultPhase));
	ResultPhase = EBFResultPhase::None;
	ResultPhaseSeconds = 0.f;
}

void ABFHUD::HandleRetryRequested()
{
	ABFPlayerController* Controller = Cast<ABFPlayerController>(GetOwningPlayerController());
	const ABFPlayerCharacter* Player = Controller ? Cast<ABFPlayerCharacter>(Controller->GetPawn()) : nullptr;
	if (Controller)
	{
		Controller->KeepHeldButtonsInert(Player && Player->InputConfig ? Player->InputConfig->FindNativeInputAction(BFGameplayTags::InputTag_Walk) : nullptr);
	}
	UBFFightFlowSubsystem* FightFlow = GetWorld()->GetSubsystem<UBFFightFlowSubsystem>();
	UE_LOG(LogBossFight, Log, TEXT("BFResult retry requested flow=%s phase=%d"), *GetNameSafe(FightFlow), static_cast<int32>(ResultPhase));
	if (FightFlow)
	{
		FightFlow->StartRetry();
	}
}

void ABFHUD::HandleTitleRequested()
{
	const TSoftObjectPtr<UWorld> TitleMap = ResultSettings ? ResultSettings->TitleMap : TSoftObjectPtr<UWorld>();
	UE_LOG(LogBossFight, Log, TEXT("BFResult title requested map=%s phase=%d"), *TitleMap.ToString(), static_cast<int32>(ResultPhase));
	if (!TitleMap.IsNull())
	{
		FadeOutResultSound();
		if (UBFFightFlowSubsystem* FightFlow = GetWorld()->GetSubsystem<UBFFightFlowSubsystem>())
		{
			FightFlow->LeaveFight();
		}
		CloseAndOpenMap(TitleMap, ResultSettings->ClosingFadeSeconds);
		// The HUD does not tick under the pause menu.
		UpdateOpeningHold();
	}
}

void ABFHUD::StartResult(EBFResultPhase NewPhase)
{
	if (bPausedByMenu || HideReasons.Has(EBFHUDHideReason::Pause))
	{
		ClosePauseMenu();
	}
	if (UBFMenuLayer* Layer = GetMenuLayer())
	{
		Layer->CloseAllMenus();
	}
	CloseResultMenu();
	FadeOutResultSound();
	ResultPhase = NewPhase;
	ResultPhaseSeconds = 0.f;
	const FBFResultBannerStyle* Style = GetBannerStyle(NewPhase);
	if (ResultBanner && Style)
	{
		ResultBanner->Play(*Style);
		bResultSoundDue = true;
	}
	UE_LOG(LogBossFight, Log, TEXT("BFResult start phase=%d text='%s' total=%.3f time=%.4f frame=%llu"), static_cast<int32>(NewPhase), Style ? *Style->Text.ToString() : TEXT(""),
		Style ? BFResultBannerRules::GetTotalSeconds(Style->GetTiming()) : 0.f, GetWorld()->GetTimeSeconds(), GFrameCounter);
}

void ABFHUD::UpdateResult(float DeltaSeconds)
{
	if (ResultPhase == EBFResultPhase::None || !ResultBanner)
	{
		return;
	}
	ResultPhaseSeconds += DeltaSeconds;
	if (ResultMenu && ResultMenu->IsOpen())
	{
		const bool bCouldChoose = ResultMenu->CanChoose();
		ResultMenu->Advance(DeltaSeconds);
		if (bCouldChoose != ResultMenu->CanChoose())
		{
			UE_LOG(LogBossFight, Log, TEXT("BFResult menu band shown blackout=%.3f elapsed=%.3f time=%.4f"), ResultMenu->GetBlackoutOpacity(), ResultMenu->GetElapsedSeconds(),
				GetWorld()->GetTimeSeconds());
		}
	}
	const bool bWasVisible = ResultBanner->IsVisible();
	ResultBanner->Advance(DeltaSeconds);
	if (bWasVisible != ResultBanner->IsVisible())
	{
		UE_LOG(LogBossFight, Log, TEXT("BFResult banner visible=%d phase=%d elapsed=%.3f time=%.4f"), ResultBanner->IsVisible() ? 1 : 0, static_cast<int32>(ResultPhase),
			ResultPhaseSeconds, GetWorld()->GetTimeSeconds());
	}
	if (bResultSoundDue && ResultBanner->IsVisible())
	{
		bResultSoundDue = false;
		if (const FBFResultBannerStyle* Style = GetBannerStyle(ResultPhase))
		{
			PlayResultSound(*Style);
		}
	}
	if (ResultSettings && BFResultBannerRules::ShouldOpenMenu(ResultPhase, ResultBanner->GetTiming(), ResultSettings->MenuDelaySeconds, ResultPhaseSeconds))
	{
		OpenResultMenu();
	}
}

const FBFResultBannerStyle* ABFHUD::GetBannerStyle(EBFResultPhase Phase) const
{
	if (!ResultSettings || Phase == EBFResultPhase::None)
	{
		return nullptr;
	}
	return Phase == EBFResultPhase::Death || Phase == EBFResultPhase::DeathMenu ? &ResultSettings->DeathBanner : &ResultSettings->VictoryBanner;
}

// A UI sound that outlives its map, like the menu sounds. The pause menu's title button opens a map from a paused game while the sound
// fades out, and the fade has to go on through both.
void ABFHUD::PlayResultSound(const FBFResultBannerStyle& Style)
{
	if (!Style.Sound)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFResultSound phase=%d has no sound settings=%s"), static_cast<int32>(ResultPhase), *GetNameSafe(ResultSettings));
		return;
	}
	constexpr bool bPersistAcrossLevelTransition = true;
	ResultSound = UGameplayStatics::SpawnSound2D(this, Style.Sound, Style.SoundVolume, 1.f, 0.f, nullptr, bPersistAcrossLevelTransition);
	UE_LOG(LogBossFight, Log, TEXT("BFResultSound plays %s volume=%.2f seconds=%.3f playing=%d time=%.4f"), *Style.Sound->GetName(), Style.SoundVolume, Style.Sound->GetDuration(),
		ResultSound && ResultSound->IsPlaying() ? 1 : 0, GetWorld()->GetTimeSeconds());
	OnResultSoundPlayed.Broadcast(*Style.Sound, Style.SoundVolume);
}

void ABFHUD::FadeOutResultSound()
{
	if (!IsValid(ResultSound) || !ResultSound->IsPlaying() || ResultSound->GetPlayState() == EAudioComponentPlayState::FadingOut)
	{
		return;
	}
	const float Seconds = ResultSettings ? ResultSettings->SoundFadeOutSeconds : 0.f;
	UE_LOG(LogBossFight, Log, TEXT("BFResultSound fades out %s seconds=%.3f phase=%d time=%.4f"), *GetNameSafe(ResultSound->Sound), Seconds, static_cast<int32>(ResultPhase),
		GetWorld()->GetTimeSeconds());
	OnResultSoundFading.Broadcast(*ResultSound->Sound, Seconds);
	ResultSound->FadeOut(Seconds, 0.f);
}

// A pause opened earlier in this frame paused the world after the world read its pause, so the HUD still ticks this frame. The result
// menu closes that pause: once paused, the HUD would not tick again and the menu's blackout would never advance (Q-021 review).
void ABFHUD::OpenResultMenu()
{
	const bool bClosedPause = bPausedByMenu || HideReasons.Has(EBFHUDHideReason::Pause);
	if (bClosedPause)
	{
		ClosePauseMenu();
	}
	ResultPhase = BFResultBannerRules::GetMenuPhase(ResultPhase);
	if (ResultMenu && ResultSettings)
	{
		ResultMenu->Open(ResultSettings->GetMenuTiming());
	}
	UBFResultMenuViewModel* ViewModel = ResultMenu;
	UBFMenuLayer* Layer = GetMenuLayer();
	UBFResultMenuWidget* Menu = Layer ? Layer->PushMenu<UBFResultMenuWidget>(ResultMenuClass, [ViewModel](UBFResultMenuWidget& Widget) { Widget.SetViewModel(ViewModel); }) : nullptr;
	if (!Menu && ResultMenu)
	{
		ResultMenu->Close();
	}
	if (Menu)
	{
		SetPlayerHUDHidden(EBFHUDHideReason::Result, true);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFResult menu opened phase=%d menu=%s active=%d menus=%d closed_pause=%d paused=%d time=%.4f"), static_cast<int32>(ResultPhase), *GetNameSafe(Menu), Menu && Menu->IsActivated() ? 1 : 0,
		Layer ? Layer->GetMenuCount() : 0, bClosedPause ? 1 : 0, GetWorld()->IsPaused() ? 1 : 0, GetWorld()->GetTimeSeconds());
}

void ABFHUD::CloseResultMenu()
{
	if (ResultMenu)
	{
		ResultMenu->Close();
	}
	if (HideReasons.Has(EBFHUDHideReason::Result))
	{
		SetPlayerHUDHidden(EBFHUDHideReason::Result, false);
		UE_LOG(LogBossFight, Log, TEXT("BFResult menu closed hud=%s"), PlayerHUDWidget ? *UEnum::GetValueAsString(PlayerHUDWidget->GetVisibility()) : TEXT("none"));
	}
}

void ABFHUD::CreatePauseMenu()
{
	PauseMenu = NewObject<UBFPauseMenuViewModel>(this);
	PauseMenu->SetTexts(PauseSettings);
	PauseMenu->OnContinueRequested.AddUObject(this, &ThisClass::HandlePauseContinue);
	PauseMenu->OnRestartRequested.AddUObject(this, &ThisClass::HandlePauseRestart);
	PauseMenu->OnControlsRequested.AddUObject(this, &ThisClass::HandlePauseControls);
	PauseMenu->OnTitleRequested.AddUObject(this, &ThisClass::HandleTitleRequested);
	PauseMenu->OnControlsBackRequested.AddUObject(this, &ThisClass::HandleControlsBack);
	UE_LOG(LogBossFight, Log, TEXT("BFPause menu class=%s guide class=%s settings=%s"), *GetNameSafe(PauseMenuClass.Get()), *GetNameSafe(ControlsGuideClass.Get()),
		*GetNameSafe(PauseSettings));
}

// The pause action comes from the player character's input config, and its keys from the mapping context the character adds.
void ABFHUD::BindPauseInput(APlayerController& PlayerController, const APawn* Pawn)
{
	const ABFPlayerCharacter* Player = Cast<ABFPlayerCharacter>(Pawn);
	const UInputAction* PauseAction = Player && Player->InputConfig ? Player->InputConfig->FindNativeInputAction(BFGameplayTags::InputTag_Pause) : nullptr;
	if (!PauseAction || PauseAction == BoundPauseAction.Get())
	{
		return;
	}
	EnableInput(&PlayerController);
	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFPause the HUD has no Enhanced Input component input=%s"), *GetNameSafe(InputComponent));
		return;
	}
	EnhancedInput->BindAction(PauseAction, ETriggerEvent::Started, this, &ThisClass::HandlePausePressed);
	BoundPauseAction = PauseAction;
	UE_LOG(LogBossFight, Log, TEXT("BFPause input bound action=%s pawn=%s"), *PauseAction->GetName(), *GetNameSafe(Pawn));
}

UBFPauseMenuWidget* ABFHUD::GetPauseMenuWidget() const
{
	return PauseMenuWidget.Get();
}

UBFControlsGuideWidget* ABFHUD::GetControlsGuideWidget() const
{
	return ControlsGuideWidget.Get();
}

bool ABFHUD::IsPauseMenuOpen() const
{
	const UBFMenuLayer* Layer = GetMenuLayer();
	return Layer && Layer->HasMenu(PauseMenuWidget.Get());
}

void ABFHUD::HandlePausePressed()
{
	if (UBFIntroSubsystem* Intro = GetIntro(); Intro && Intro->IsRunning())
	{
		Intro->TrySkip();
		return;
	}
	TryOpenPauseMenu();
}

UBFIntroSubsystem* ABFHUD::GetIntro() const
{
	return GetWorld()->GetSubsystem<UBFIntroSubsystem>();
}

void ABFHUD::UpdateIntro()
{
	const UBFIntroSubsystem* Intro = GetIntro();
	SetPlayerHUDHidden(EBFHUDHideReason::Intro, Intro && Intro->HoldsTheFight());
	UpdateOpeningHold();
	if (!IntroSkipWidget)
	{
		return;
	}
	if (Intro && BFIntroRules::CanSkip(Intro->GetPhase()))
	{
		UpdateIntroSkipKey();
	}
	else if (IntroSkipForGamepad.IsSet())
	{
		IntroSkipForGamepad.Reset();
		IntroSkipWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void ABFHUD::UpdateIntroSkipKey()
{
	const APlayerController* PlayerController = GetOwningPlayerController();
	const UCommonInputSubsystem* Input = PlayerController ? UCommonInputSubsystem::Get(PlayerController->GetLocalPlayer()) : nullptr;
	const bool bGamepad = Input && Input->GetCurrentInputType() == ECommonInputType::Gamepad;
	if (IntroSkipForGamepad == bGamepad)
	{
		return;
	}
	const ABFPlayerCharacter* Player = Cast<ABFPlayerCharacter>(BoundPawn.Get());
	const UInputMappingContext* Context = Player ? Player->DefaultMappingContext.Get() : nullptr;
	const UInputAction* PauseAction = BoundPauseAction.Get();
	const FKey Key = Context && PauseAction ? BFControlsGuideRules::FindKey(Context->GetMappings(), *PauseAction, bGamepad) : EKeys::Invalid;
	IntroSkipForGamepad = bGamepad;
	if (PauseSettings && Key.IsValid())
	{
		IntroSkipWidget->SetKey(BFControlsGuideRules::GetGlyph(Key, PauseSettings->KeyGlyphs, PauseSettings->KeyboardKeyBrush, PauseSettings->GamepadKeyBrush));
		IntroSkipWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFHUD intro skip line key=%s gamepad=%d settings=%s"), *Key.ToString(), bGamepad ? 1 : 0, *GetNameSafe(PauseSettings));
}

void ABFHUD::SetPlayerHUDHidden(EBFHUDHideReason Reason, bool bHide)
{
	if (!HideReasons.Set(Reason, bHide) || !PlayerHUDWidget)
	{
		return;
	}
	if (bHide)
	{
		PlayerHUDVisibilityBeforeHiding = PlayerHUDWidget->GetVisibility();
	}
	PlayerHUDWidget->SetVisibility(bHide ? ESlateVisibility::Collapsed : PlayerHUDVisibilityBeforeHiding);
}

bool ABFHUD::TryOpenPauseMenu()
{
	UBFMenuLayer* Layer = GetMenuLayer();
	const int32 Menus = Layer ? Layer->GetActiveMenuCount() : -1;
	const UBFIntroSubsystem* Intro = GetIntro();
	const bool bAlreadyOpen = bPausedByMenu || HideReasons.Has(EBFHUDHideReason::Pause);
	if (!Layer || !PauseMenuClass || !BFPauseRules::CanOpen(ResultPhase, Menus, bAlreadyOpen, Intro && Intro->IsRunning()))
	{
		UE_LOG(LogBossFight, Log, TEXT("BFPause refused phase=%d menus=%d open=%d class=%s"), static_cast<int32>(ResultPhase), Menus, bAlreadyOpen ? 1 : 0,
			*GetNameSafe(PauseMenuClass.Get()));
		return false;
	}
	UBFPauseMenuViewModel* ViewModel = PauseMenu;
	UBFPauseMenuWidget* Menu = Layer->PushMenu<UBFPauseMenuWidget>(PauseMenuClass, [ViewModel](UBFPauseMenuWidget& Widget) { Widget.SetViewModel(ViewModel); });
	PauseMenuWidget = Menu;
	if (Menu)
	{
		Menu->PlayMenuSound(EBFMenuSound::Open);
		bPausedByMenu = UGameplayStatics::SetGamePaused(this, true);
		// The menu takes the fight HUD's place while the game stands still.
		SetPlayerHUDHidden(EBFHUDHideReason::Pause, true);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFPause opened menu=%s active=%d menus=%d paused=%d time=%.4f"), *GetNameSafe(Menu), Menu && Menu->IsActivated() ? 1 : 0, Layer->GetMenuCount(),
		bPausedByMenu ? 1 : 0, GetWorld()->GetTimeSeconds());
	return Menu != nullptr;
}

// The pause menu lies under the guide when the guide is open, so it goes first: a menu under the top one leaves at once, and the top
// one closes through its deactivation without bringing the one under it back.
void ABFHUD::ClosePauseMenu()
{
	if (UBFMenuLayer* Layer = GetMenuLayer())
	{
		if (UBFPauseMenuWidget* Menu = PauseMenuWidget.Get(); Menu && Layer->HasMenu(Menu))
		{
			Layer->RemoveMenu(*Menu);
		}
		if (UBFControlsGuideWidget* Guide = ControlsGuideWidget.Get(); Guide && Layer->HasMenu(Guide))
		{
			Layer->RemoveMenu(*Guide);
		}
	}
	if (bPausedByMenu)
	{
		UGameplayStatics::SetGamePaused(this, false);
		bPausedByMenu = false;
	}
	SetPlayerHUDHidden(EBFHUDHideReason::Pause, false);
	UE_LOG(LogBossFight, Log, TEXT("BFPause closed paused=%d time=%.4f"), GetWorld()->IsPaused() ? 1 : 0, GetWorld()->GetTimeSeconds());
}

void ABFHUD::HandlePauseContinue()
{
	ClosePauseMenu();
}

// The restart keeps the buttons held through it inert, as the retry after a death does (Q-012). That waits for the world to stand,
// before the menu closes: once the world runs, the held keys would start their actions anew.
void ABFHUD::HandlePauseRestart()
{
	ABFPlayerController* Controller = Cast<ABFPlayerController>(GetOwningPlayerController());
	if (Controller)
	{
		Controller->KeepHeldButtonsInert();
	}
	ClosePauseMenu();
	UBFFightFlowSubsystem* FightFlow = GetWorld()->GetSubsystem<UBFFightFlowSubsystem>();
	UE_LOG(LogBossFight, Log, TEXT("BFPause restart requested flow=%s controller=%s"), *GetNameSafe(FightFlow), *GetNameSafe(Controller));
	if (FightFlow)
	{
		FightFlow->StartRetry();
	}
}

void ABFHUD::HandleMapOpening()
{
	if (bPausedByMenu || HideReasons.Has(EBFHUDHideReason::Pause))
	{
		ClosePauseMenu();
	}
}

// The rows are read from the mapping context the player character adds, each time the guide opens.
void ABFHUD::HandlePauseControls()
{
	UBFMenuLayer* Layer = GetMenuLayer();
	const ABFPlayerCharacter* Player = Cast<ABFPlayerCharacter>(BoundPawn.Get());
	const UInputMappingContext* Context = Player ? Player->DefaultMappingContext.Get() : nullptr;
	if (!Layer || !ControlsGuideClass || !Context || !PauseSettings)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFPause controls guide cannot open layer=%s class=%s context=%s settings=%s"), *GetNameSafe(Layer), *GetNameSafe(ControlsGuideClass.Get()),
			*GetNameSafe(Context), *GetNameSafe(PauseSettings));
		return;
	}
	PauseMenu->SetRows(BFControlsGuideRules::BuildRowViews(Context->GetMappings(), PauseSettings->KeyGlyphs, PauseSettings->KeyboardKeyBrush, PauseSettings->GamepadKeyBrush));
	UBFPauseMenuViewModel* ViewModel = PauseMenu;
	UBFControlsGuideWidget* Guide = Layer->PushMenu<UBFControlsGuideWidget>(ControlsGuideClass, [ViewModel](UBFControlsGuideWidget& Widget) { Widget.SetViewModel(ViewModel); });
	ControlsGuideWidget = Guide;
	UE_LOG(LogBossFight, Log, TEXT("BFPause controls guide=%s context=%s rows=%d menus=%d"), *GetNameSafe(Guide), *Context->GetName(), PauseMenu->GetRows().Num(), Layer->GetMenuCount());
}

void ABFHUD::HandleControlsBack()
{
	UBFMenuLayer* Layer = GetMenuLayer();
	UBFControlsGuideWidget* Guide = ControlsGuideWidget.Get();
	if (Layer && Guide && Layer->HasMenu(Guide))
	{
		Layer->RemoveMenu(*Guide);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFPause controls guide closed menus=%d"), Layer ? Layer->GetMenuCount() : -1);
}
