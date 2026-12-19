#pragma once

#include "GameFramework/HUD.h"
#include "BFMenuHUD.generated.h"

class APlayerController;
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

private:
	UPROPERTY()
	TObjectPtr<UBFMenuLayer> MenuLayer;
};
