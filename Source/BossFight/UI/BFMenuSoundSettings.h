#pragma once

#include "Engine/DataAsset.h"
#include "BFMenuSoundSettings.generated.h"

class USoundBase;

enum class EBFMenuSound : uint8
{
	Open,
	Move,
	Confirm,
	Cancel
};

USTRUCT(BlueprintType)
struct BOSSFIGHT_API FBFMenuSoundStyle
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound")
	TObjectPtr<USoundBase> Sound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = 0.0, ClampMax = 4.0, Units = "Multiplier"))
	float Volume = 1.f;
};

// The sounds every menu shares (spec Q-023 AC4).
UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFMenuSoundSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	const FBFMenuSoundStyle& GetStyle(EBFMenuSound Which) const;

	// The pause menu opens, or the result menu's prompt band starts to appear.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu")
	FBFMenuSoundStyle Open;

	// The selection moves to another button.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu")
	FBFMenuSoundStyle Move;

	// A button is chosen.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu")
	FBFMenuSoundStyle Confirm;

	// A back button is chosen, or a key steps back or closes the menu.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu")
	FBFMenuSoundStyle Cancel;
};
