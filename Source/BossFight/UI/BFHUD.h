#pragma once

#include "GameFramework/HUD.h"
#include "BFHUD.generated.h"

class ABFBossCharacter;
class APawn;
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

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void BindToPawn(APawn* Pawn);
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

	TWeakObjectPtr<APawn> BoundPawn;
	TWeakObjectPtr<ABFBossCharacter> BoundBoss;
	TWeakObjectPtr<const UBFLockOnComponent> BoundLockOn;
};
