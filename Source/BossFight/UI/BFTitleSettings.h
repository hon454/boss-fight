#pragma once

#include "Engine/DataAsset.h"
#include "BFTitleSettings.generated.h"

class UWorld;

// Every text of the title screen, the map its start button opens (spec Q-006 AC4) and the fades around it (spec Q-104).
UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFTitleSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	// The game's name, shown at the top of the title screen.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Text")
	FText GameName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Text")
	FText StartLabel;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Text")
	FText QuitLabel;

	// The map the start button opens.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Start")
	TSoftObjectPtr<UWorld> FightMap;

	// The title clears from black over this time, at the start of the game and on the way back from the fight.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fades", meta = (ClampMin = 0.0, Units = "s"))
	float OpeningFadeSeconds = 0.f;

	// From the start button to black, where the fight's map opens. The music's fade (DA_TitleMusic) goes with it.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fades", meta = (ClampMin = 0.0, Units = "s"))
	float ClosingFadeSeconds = 0.f;
};
