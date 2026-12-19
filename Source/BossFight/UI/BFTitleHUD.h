#pragma once

#include "UI/BFMenuHUD.h"
#include "BFTitleHUD.generated.h"

class UBFTitleScreenViewModel;
class UBFTitleScreenWidget;
class UBFTitleSettings;

// The title map's HUD: no game HUD, only the title screen on the menu layer. Start opens the fight map, quit asks the game to end.
UCLASS()
class BOSSFIGHT_API ABFTitleHUD : public ABFMenuHUD
{
	GENERATED_BODY()

public:
	UBFTitleScreenViewModel* GetTitleScreen() const { return TitleScreen; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Title")
	TSubclassOf<UBFTitleScreenWidget> TitleScreenClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Title")
	TObjectPtr<const UBFTitleSettings> TitleSettings;

protected:
	virtual void BeginPlay() override;

private:
	void HandleStartRequested();
	void HandleQuitRequested();

	UPROPERTY()
	TObjectPtr<UBFTitleScreenViewModel> TitleScreen;
};
