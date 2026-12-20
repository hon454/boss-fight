#pragma once

#include "Engine/DataAsset.h"
#include "Styling/SlateBrush.h"
#include "UI/BFControlsGuideRules.h"
#include "BFPauseMenuSettings.generated.h"

// Every text of the pause menu and the controls guide, and how the guide draws keys (spec Q-007). The guide's action names and keys
// come from the player's mapping context, not from here.
UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFPauseMenuSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu")
	FText MenuTitle;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu")
	FText ContinueLabel;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu")
	FText RestartLabel;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu")
	FText ControlsLabel;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu")
	FText TitleLabel;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Controls Guide")
	FText ControlsTitle;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Controls Guide")
	FText ActionHeader;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Controls Guide")
	FText KeyboardHeader;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Controls Guide")
	FText GamepadHeader;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Controls Guide")
	FText BackLabel;

	// Labels and pictures of the keys the guide names. Gamepad buttons carry Xbox labels on their pictures; keyboard and mouse keys are
	// written as text, so their pictures go unused (BFControlsGuideRules::IsTextOnlyKey).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Controls Guide", meta = (TitleProperty = "Key"))
	TArray<FBFKeyGlyph> KeyGlyphs;

	// The picture under a keyboard or mouse key that KeyGlyphs does not list. Unused while those keys are written as text.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Controls Guide")
	FSlateBrush KeyboardKeyBrush;

	// The picture under a gamepad button that KeyGlyphs does not list.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Controls Guide")
	FSlateBrush GamepadKeyBrush;
};
