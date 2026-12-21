#pragma once

#include "Containers/Ticker.h"
#include "GameFramework/HUD.h"
#include "BFMenuHUD.generated.h"

class APlayerController;
class IInputProcessor;
class UBFMenuLayer;

// The HUD that owns the menu layer (ADR 0011). The fight's HUD and the title's HUD both derive from it, so every map with menus
// finds its layer the same way.
UCLASS(Abstract)
class BOSSFIGHT_API ABFMenuHUD : public AHUD
{
	GENERATED_BODY()

public:
	UBFMenuLayer* GetMenuLayer() const { return MenuLayer; }

	// The menu layer of the player's HUD, or null when the HUD is not an ABFMenuHUD.
	static UBFMenuLayer* FindMenuLayer(const APlayerController* PlayerController);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// Opens the map a moment after the call, so the confirm sound of the choice starts before the load. Until then no press gets through:
	// the menu still stands and its other buttons would act.
	void OpenMapAfterSound(const TSoftObjectPtr<UWorld>& Map);
	// Runs right before the map opens.
	virtual void HandleMapOpening() {}

private:
	void StopWaitingForMap();

	// The core ticker also runs in a paused world. The pause menu stays open during the wait.
	FTSTicker::FDelegateHandle OpenMapTicker;
	TSharedPtr<IInputProcessor> InputBlock;

	UPROPERTY()
	TObjectPtr<UBFMenuLayer> MenuLayer;
};
