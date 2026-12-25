#pragma once

#include "UI/BFMenuHUD.h"
#include "BFTitleHUD.generated.h"

class UBFMusicComponent;
class UBFTitleScreenViewModel;
class UBFTitleScreenWidget;
class UBFTitleSettings;

// The title map's HUD: no game HUD, only the title screen on the menu layer and its music. Start opens the fight map, quit asks the game to end.
UCLASS()
class BOSSFIGHT_API ABFTitleHUD : public ABFMenuHUD
{
	GENERATED_BODY()

public:
	ABFTitleHUD();

	UBFTitleScreenViewModel* GetTitleScreen() const { return TitleScreen; }
	const UBFMusicComponent* GetTitleMusic() const { return TitleMusic; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Title")
	TSubclassOf<UBFTitleScreenWidget> TitleScreenClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Title")
	TObjectPtr<const UBFTitleSettings> TitleSettings;

protected:
	virtual void BeginPlay() override;

private:
	void HandleStartRequested();
	void HandleQuitRequested();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Title", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UBFMusicComponent> TitleMusic;

	UPROPERTY()
	TObjectPtr<UBFTitleScreenViewModel> TitleScreen;
};
