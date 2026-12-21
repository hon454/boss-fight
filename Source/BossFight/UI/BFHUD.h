#pragma once

#include "UI/BFMenuHUD.h"
#include "Components/SlateWrapperTypes.h"
#include "GameplayTagContainer.h"
#include "UI/BFResultBannerRules.h"
#include "BFHUD.generated.h"

class ABFBossCharacter;
class APawn;
class APlayerController;
class UAbilitySystemComponent;
class UBFControlsGuideWidget;
class UBFMenuLayer;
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
class UUserWidget;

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

	// What the pause key does in the fight: opens the pause menu and pauses the game, unless the menu may not open now (spec Q-007 AC4).
	bool TryOpenPauseMenu();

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

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void HandleMapOpening() override;

private:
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
	void OpenResultMenu();
	// Clears the result menu's blackout and gives the fight HUD back. The retry, a death and the end of play all pass through it.
	void CloseResultMenu();
	void UpdateLockOnReticle(const APlayerController& PlayerController, float DeltaSeconds);
	void UpdateBossHealthBar(float DeltaSeconds);
	void BindToBoss(ABFBossCharacter* Boss);
	void CreatePauseMenu();
	void BindPauseInput(APlayerController& PlayerController, const APawn* Pawn);
	void HandlePausePressed();
	void ClosePauseMenu();
	void HandlePauseContinue();
	void HandlePauseRestart();
	void HandlePauseControls();
	void HandleControlsBack();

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

	TWeakObjectPtr<UBFPauseMenuWidget> PauseMenuWidget;
	TWeakObjectPtr<UBFControlsGuideWidget> ControlsGuideWidget;
	TWeakObjectPtr<const UInputAction> BoundPauseAction;
	bool bPausedByMenu = false;
	// The pause menu hid the fight HUD, which had PlayerHUDVisibilityBeforePause, and closing the menu gives it back.
	bool bHidPlayerHUDForPause = false;
	ESlateVisibility PlayerHUDVisibilityBeforePause = ESlateVisibility::Visible;

	// The result menu hid the fight HUD, which had PlayerHUDVisibilityBeforeResult, and closing the menu gives it back (spec Q-021 AC1).
	bool bHidPlayerHUDForResult = false;
	ESlateVisibility PlayerHUDVisibilityBeforeResult = ESlateVisibility::Visible;

	EBFResultPhase ResultPhase = EBFResultPhase::None;
	float ResultPhaseSeconds = 0.f;
	TWeakObjectPtr<UAbilitySystemComponent> DeathWatchedASC;
	FDelegateHandle DeathWatchHandle;

	TWeakObjectPtr<APawn> BoundPawn;
	TWeakObjectPtr<ABFBossCharacter> BoundBoss;
	TWeakObjectPtr<const UBFLockOnComponent> BoundLockOn;
};
