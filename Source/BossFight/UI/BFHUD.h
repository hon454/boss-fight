#pragma once

#include "GameFramework/HUD.h"
#include "BFHUD.generated.h"

class APawn;
class UBFHealthBarSettings;
class UBFFlaskViewModel;
class UBFHealthBarViewModel;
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
	UUserWidget* GetPlayerHUDWidget() const { return PlayerHUDWidget; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD")
	TSubclassOf<UUserWidget> PlayerHUDWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD")
	TObjectPtr<const UBFHealthBarSettings> PlayerHealthBarSettings;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD")
	TObjectPtr<const UBFHealthBarSettings> PlayerStaminaBarSettings;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void BindToPawn(APawn* Pawn);

	UPROPERTY()
	TObjectPtr<UUserWidget> PlayerHUDWidget;

	UPROPERTY()
	TObjectPtr<UBFHealthBarViewModel> PlayerHealthBar;

	UPROPERTY()
	TObjectPtr<UBFStaminaBarViewModel> PlayerStaminaBar;

	UPROPERTY()
	TObjectPtr<UBFFlaskViewModel> PlayerFlask;

	TWeakObjectPtr<APawn> BoundPawn;
};
