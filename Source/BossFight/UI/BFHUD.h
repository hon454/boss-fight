#pragma once

#include "GameFramework/HUD.h"
#include "GameplayTagContainer.h"
#include "UI/BFResultBannerRules.h"
#include "BFHUD.generated.h"

class ABFBossCharacter;
class APawn;
class APlayerController;
class UAbilitySystemComponent;
class UBFMenuLayer;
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
class UUserWidget;

UCLASS()
class BOSSFIGHT_API ABFHUD : public AHUD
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
	UBFMenuLayer* GetMenuLayer() const { return MenuLayer; }
	UBFResultBannerViewModel* GetResultBanner() const { return ResultBanner; }
	UUserWidget* GetResultBannerWidget() const { return ResultBannerWidget; }
	UBFResultMenuViewModel* GetResultMenu() const { return ResultMenu; }

	// The menu layer of the player's HUD, or null when the HUD is not an ABFHUD.
	static UBFMenuLayer* FindMenuLayer(const APlayerController* PlayerController);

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

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void CreateMenuLayer(APlayerController& PlayerController);
	void CreateResultScreen(APlayerController& PlayerController);
	void BindToPawn(APawn* Pawn);
	void BindPlayerDeath(UAbilitySystemComponent* ASC);
	void HandlePlayerDeadTagChanged(const FGameplayTag Tag, int32 NewCount);
	void HandleBossDefeated(ABFBossCharacter& Boss);
	void HandleRetryStarted(int32 RetryCount);
	void HandleRetryRequested();
	void StartResult(EBFResultPhase NewPhase);
	void UpdateResult(float DeltaSeconds);
	void OpenResultMenu();
	void UpdateLockOnReticle(const APlayerController& PlayerController, float DeltaSeconds);
	void UpdateBossHealthBar(float DeltaSeconds);
	void BindToBoss(ABFBossCharacter* Boss);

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
	TObjectPtr<UBFMenuLayer> MenuLayer;

	UPROPERTY()
	TObjectPtr<UUserWidget> ResultBannerWidget;

	UPROPERTY()
	TObjectPtr<UBFResultBannerViewModel> ResultBanner;

	UPROPERTY()
	TObjectPtr<UBFResultMenuViewModel> ResultMenu;

	EBFResultPhase ResultPhase = EBFResultPhase::None;
	float ResultPhaseSeconds = 0.f;
	TWeakObjectPtr<UAbilitySystemComponent> DeathWatchedASC;
	FDelegateHandle DeathWatchHandle;

	TWeakObjectPtr<APawn> BoundPawn;
	TWeakObjectPtr<ABFBossCharacter> BoundBoss;
	TWeakObjectPtr<const UBFLockOnComponent> BoundLockOn;
};
