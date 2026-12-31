#pragma once

#include "UI/BFMenuHUD.h"
#include "BFTitleHUD.generated.h"

class UBFMusicComponent;
class UBFTitleScreenViewModel;
class UBFTitleScreenWidget;
class UBFTitleSettings;

// The title map's HUD: no game HUD, only the title screen on the menu layer and its music. Start opens the fight map once the pipelines are built (Q-175), quit asks the game to end.
UCLASS()
class BOSSFIGHT_API ABFTitleHUD : public ABFMenuHUD
{
	GENERATED_BODY()

public:
	ABFTitleHUD();

	virtual void Tick(float DeltaSeconds) override;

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
	void UpdateShaderPrep();
	void OpenFight();

	struct FShaderPrep
	{
		double StartSeconds = 0.0;
		uint32 NumAtStart = 0;
	};
	TOptional<FShaderPrep> ShaderPrep;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Title", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UBFMusicComponent> TitleMusic;

	UPROPERTY()
	TObjectPtr<UBFTitleScreenViewModel> TitleScreen;
};
