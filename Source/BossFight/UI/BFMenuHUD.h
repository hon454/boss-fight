#pragma once

#include "Containers/Ticker.h"
#include "GameFramework/HUD.h"
#include "BFMenuHUD.generated.h"

class APlayerController;
class IInputProcessor;
class UBFBlackCoverWidget;
class UBFMenuLayer;

// The HUD that owns the menu layer (ADR 0011). The fight's HUD and the title's HUD both derive from it, so every map with menus
// finds its layer the same way.
UCLASS(Abstract)
class BOSSFIGHT_API ABFMenuHUD : public AHUD
{
	GENERATED_BODY()

public:
	// A sound starts two or three audio updates after the call that plays it, and a map load holds the updates back. Without this wait the
	// confirm sound started only when the load was over, 1.2 s after the first press on Start.
	static constexpr double OpenMapDelaySeconds = 0.1;

	UBFMenuLayer* GetMenuLayer() const { return MenuLayer; }
	// Black over everything, the menus too.
	UBFBlackCoverWidget* GetMapCover() const { return MapCover; }

	// The menu layer of the player's HUD, or null when the HUD is not an ABFMenuHUD.
	static UBFMenuLayer* FindMenuLayer(const APlayerController* PlayerController);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// No press gets through until the load: the menu still stands and its other buttons would act.
	void CloseAndOpenMap(const TSoftObjectPtr<UWorld>& Map, float CloseSeconds);
	bool IsMapClosing() const { return OpenMapTicker.IsValid(); }
	// Runs right before the map opens.
	virtual void HandleMapOpening() {}

private:
	void StopWaitingForMap();

	// The core ticker also runs in a paused world. The pause menu stays open during the wait.
	FTSTicker::FDelegateHandle OpenMapTicker;
	TSharedPtr<IInputProcessor> InputBlock;

	UPROPERTY()
	TObjectPtr<UBFMenuLayer> MenuLayer;

	UPROPERTY()
	TObjectPtr<UBFBlackCoverWidget> MapCover;
};
