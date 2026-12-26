#pragma once

#include "UI/BFMenuHUD.h"
#include "Components/SlateWrapperTypes.h"
#include "GameplayTagContainer.h"
#include "UI/BFHUDVisibilityRules.h"
#include "UI/BFResultBannerRules.h"
#include "BFHUD.generated.h"

class ABFBossCharacter;
class APawn;
class APlayerController;
class UAbilitySystemComponent;
class UAudioComponent;
class UBFControlsGuideWidget;
class UBFIntroSkipWidget;
class UBFIntroSubsystem;
class UBFMenuLayer;
class UBFBlackCoverWidget;
class UBFPauseMenuSettings;
class UBFPauseMenuViewModel;
class UBFPauseMenuWidget;
class UBFResultBannerViewModel;
class UBFResultMenuViewModel;
class UBFResultMenuWidget;
class UBFResultSettings;
class UBFBossHealthBarSettings;
class UBFBossHealthBarViewModel;
class UBFHealthBarSettings;
class UBFFlaskIconSettings;
class UBFFlaskViewModel;
class UBFHealthBarViewModel;
class UBFLockOnComponent;
class UBFLockOnReticleSettings;
class UBFLockOnReticleViewModel;
class UBFStaminaBarViewModel;
class UInputAction;
class USoundBase;
class UUserWidget;

struct FBFResultBannerStyle;

DECLARE_MULTICAST_DELEGATE_TwoParams(FBFOnResultSound, const USoundBase&, float);

UCLASS()
class BOSSFIGHT_API ABFHUD : public ABFMenuHUD
{
	GENERATED_BODY()

public:
	ABFHUD();

	virtual void Tick(float DeltaSeconds) override;

	UBFHealthBarViewModel* GetPlayerHealthBar() const { return PlayerHealthBar; }
	UBFStaminaBarViewModel* GetPlayerStaminaBar() const { return PlayerStaminaBar; }
	UBFFlaskViewModel* GetPlayerFlask() const { return PlayerFlask; }
	UBFLockOnReticleViewModel* GetLockOnReticle() const { return LockOnReticle; }
	UBFBossHealthBarViewModel* GetBossHealthBar() const { return BossHealthBar; }
	UUserWidget* GetPlayerHUDWidget() const { return PlayerHUDWidget; }
	UBFResultBannerViewModel* GetResultBanner() const { return ResultBanner; }
	UUserWidget* GetResultBannerWidget() const { return ResultBannerWidget; }
	UBFResultMenuViewModel* GetResultMenu() const { return ResultMenu; }
	EBFResultPhase GetResultPhase() const { return ResultPhase; }
	float GetResultPhaseSeconds() const { return ResultPhaseSeconds; }
	UBFPauseMenuViewModel* GetPauseMenu() const { return PauseMenu; }
	UBFPauseMenuWidget* GetPauseMenuWidget() const;
	UBFControlsGuideWidget* GetControlsGuideWidget() const;
	bool IsPauseMenuOpen() const;
	UBFIntroSkipWidget* GetIntroSkipWidget() const { return IntroSkipWidget; }
	UBFBlackCoverWidget* GetOpeningCover() const { return OpeningCover; }
	bool IsPlayerHUDHidden() const { return HideReasons.IsHidden(); }

	// What the pause key does: skips the boss intro while it runs (spec Q-008 AC3), and opens the pause menu in the fight.
	void HandlePausePressed();
	// Opens the pause menu and pauses the game, unless the menu may not open now (spec Q-007 AC4).
	bool TryOpenPauseMenu();

	// For the tests: a banner's sound starts, with its volume, or starts to fade out, with the seconds it takes.
	static FBFOnResultSound OnResultSoundPlayed;
	static FBFOnResultSound OnResultSoundFading;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD")
	TSubclassOf<UUserWidget> PlayerHUDWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD")
	TObjectPtr<const UBFHealthBarSettings> PlayerHealthBarSettings;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD")
	TObjectPtr<const UBFHealthBarSettings> PlayerStaminaBarSettings;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD")
	TObjectPtr<const UBFFlaskIconSettings> FlaskIconSettings;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD")
	TObjectPtr<const UBFLockOnReticleSettings> LockOnReticleSettings;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD")
	TObjectPtr<const UBFBossHealthBarSettings> BossHealthBarSettings;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Result")
	TSubclassOf<UUserWidget> ResultBannerWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Result")
	TSubclassOf<UBFResultMenuWidget> ResultMenuClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Result")
	TObjectPtr<const UBFResultSettings> ResultSettings;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pause")
	TSubclassOf<UBFPauseMenuWidget> PauseMenuClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pause")
	TSubclassOf<UBFControlsGuideWidget> ControlsGuideClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pause")
	TObjectPtr<const UBFPauseMenuSettings> PauseSettings;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro")
	TSubclassOf<UBFIntroSkipWidget> IntroSkipWidgetClass;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void HandleMapOpening() override;

private:
	// Black over the HUD and the banners, under the menus.
	void CoverOpening();
	void UpdateOpeningHold();
	void CreateResultScreen(APlayerController& PlayerController);
	void BindToPawn(APawn* Pawn);
	void BindPlayerDeath(UAbilitySystemComponent* ASC);
	void HandlePlayerDeadTagChanged(const FGameplayTag Tag, int32 NewCount);
	void HandleBossDefeated(ABFBossCharacter& Boss);
	void HandleRetryStarted(int32 RetryCount);
	void HandleRetryRequested();
	void HandleTitleRequested();
	void StartResult(EBFResultPhase NewPhase);
	void UpdateResult(float DeltaSeconds);
	const FBFResultBannerStyle* GetBannerStyle(EBFResultPhase Phase) const;
	void PlayResultSound(const FBFResultBannerStyle& Style);
	void FadeOutResultSound();
	void OpenResultMenu();
	// Clears the result menu's blackout and gives the fight HUD back. The retry, a death and the end of play all pass through it.
	void CloseResultMenu();
	void UpdateLockOnReticle(const APlayerController& PlayerController, float DeltaSeconds);
	void UpdateBossHealthBar(float DeltaSeconds);
	void BindToBoss(ABFBossCharacter* Boss);
	void CreatePauseMenu();
	void BindPauseInput(APlayerController& PlayerController, const APawn* Pawn);
	void ClosePauseMenu();
	void HandlePauseContinue();
	void HandlePauseRestart();
	void HandlePauseControls();
	void HandleControlsBack();
	UBFIntroSubsystem* GetIntro() const;
	void UpdateIntro();
	void UpdateIntroSkipKey();
	// The fight HUD gives its place to something else, and comes back as it was when no reason is left.
	void SetPlayerHUDHidden(EBFHUDHideReason Reason, bool bHide);

	UPROPERTY()
	TObjectPtr<UUserWidget> PlayerHUDWidget;

	UPROPERTY()
	TObjectPtr<UBFHealthBarViewModel> PlayerHealthBar;

	UPROPERTY()
	TObjectPtr<UBFStaminaBarViewModel> PlayerStaminaBar;

	UPROPERTY()
	TObjectPtr<UBFFlaskViewModel> PlayerFlask;

	UPROPERTY()
	TObjectPtr<UBFLockOnReticleViewModel> LockOnReticle;

	UPROPERTY()
	TObjectPtr<UBFBossHealthBarViewModel> BossHealthBar;

	UPROPERTY()
	TObjectPtr<UUserWidget> ResultBannerWidget;

	UPROPERTY()
	TObjectPtr<UBFResultBannerViewModel> ResultBanner;

	UPROPERTY()
	TObjectPtr<UBFResultMenuViewModel> ResultMenu;

	UPROPERTY()
	TObjectPtr<UBFPauseMenuViewModel> PauseMenu;

	// The sound of the last banner. It outlives its map, and this reference lets it fade out for as long as it plays.
	UPROPERTY()
	TObjectPtr<UAudioComponent> ResultSound;

	UPROPERTY()
	TObjectPtr<UBFIntroSkipWidget> IntroSkipWidget;

	UPROPERTY()
	TObjectPtr<UBFBlackCoverWidget> OpeningCover;

	TWeakObjectPtr<UBFPauseMenuWidget> PauseMenuWidget;
	TWeakObjectPtr<UBFControlsGuideWidget> ControlsGuideWidget;
	TWeakObjectPtr<const UInputAction> BoundPauseAction;
	bool bPausedByMenu = false;

	FBFHUDHideReasons HideReasons;
	ESlateVisibility PlayerHUDVisibilityBeforeHiding = ESlateVisibility::Visible;
	// The skip line's key is for this device. Unset while the line is hidden.
	TOptional<bool> IntroSkipForGamepad;

	EBFResultPhase ResultPhase = EBFResultPhase::None;
	// The banner has not come on screen yet, and its sound comes with it. A banner with no delay and no fade-in is on screen from the start.
	bool bResultSoundDue = false;
	float ResultPhaseSeconds = 0.f;
	TWeakObjectPtr<UAbilitySystemComponent> DeathWatchedASC;
	FDelegateHandle DeathWatchHandle;

	TWeakObjectPtr<APawn> BoundPawn;
	TWeakObjectPtr<ABFBossCharacter> BoundBoss;
	TWeakObjectPtr<const UBFLockOnComponent> BoundLockOn;
};
