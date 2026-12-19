#pragma once

#include "Engine/DataAsset.h"
#include "BFTitleSettings.generated.h"

class UWorld;

// Every text of the title screen and the map its start button opens (spec Q-006 AC4).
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
};
