#pragma once

#include "Engine/DataAsset.h"
#include "Fonts/SlateFontInfo.h"
#include "UI/BFResultBannerRules.h"
#include "BFResultSettings.generated.h"

class USoundBase;
class UWorld;

// One result banner: a dark band across the middle of the screen with one line of text on it.
USTRUCT(BlueprintType)
struct BOSSFIGHT_API FBFResultBannerStyle
{
	GENERATED_BODY()

	FBFResultBannerTiming GetTiming() const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Text")
	FText Text;

	// Font face and size. The size is in points on a 1080 pixel high screen.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Text")
	FSlateFontInfo Font;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Text")
	FLinearColor TextColor = FLinearColor::White;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Text", meta = (ClampMin = 0.1, ClampMax = 4.0, Units = "Multiplier"))
	float TextStartScale = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Text", meta = (ClampMin = 0.1, ClampMax = 4.0, Units = "Multiplier"))
	float TextEndScale = 1.f;

	// Colour of the band. The band texture (T_UI_Elements_Shadow) has an alpha of 0.5 at most and the banner draws it twice, so an alpha a
	// gives an opacity of 1 - (1 - a / 2)^2 at full presence: 1 gives 0.75, 0.8 gives 0.64.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Band")
	FLinearColor BandColor = FLinearColor::Black;

	// Band height as a share of the screen height.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Band", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float BandHeight = 0.f;

	// From the result (death, or the boss running out of HP) to the start of the fade-in.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = 0.0, Units = "s"))
	float DelaySeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = 0.0, Units = "s"))
	float FadeInSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = 0.0, Units = "s"))
	float HoldSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = 0.0, Units = "s"))
	float FadeOutSeconds = 0.f;

	// Played once when the banner starts to fade in (spec Q-024 AC1).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound")
	TObjectPtr<USoundBase> Sound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = 0.0, ClampMax = 4.0, Units = "Multiplier"))
	float SoundVolume = 1.f;
};

// Every text and audiovisual value of the result screens (spec Q-005 AC4).
UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFResultSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	FBFResultMenuTiming GetMenuTiming() const;
	FBFResultBannerTiming GetOpeningTiming() const;

	// Shown when the player dies.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death")
	FBFResultBannerStyle DeathBanner;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Victory")
	FBFResultBannerStyle VictoryBanner;

	// What is left of a banner's sound fades out over this time when a new result, a retry or a chosen button cuts it (spec Q-024 AC2).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = 0.0, Units = "s"))
	float SoundFadeOutSeconds = 0.f;

	// From the end of either banner to the result menu, which opens on the blackout.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu", meta = (ClampMin = 0.0, Units = "s"))
	float MenuDelaySeconds = 0.f;

	// The result menu darkens the screen to black over this time, and its prompt band fades in after it (spec Q-021 AC1).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu", meta = (ClampMin = 0.0, Units = "s"))
	float BlackoutSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu", meta = (ClampMin = 0.0, Units = "s"))
	float PromptFadeInSeconds = 0.f;

	// The line above the two buttons on the prompt band.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu")
	FText PromptText;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu")
	FText RetryLabel;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu")
	FText TitleLabel;

	// The map the title button opens.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu")
	TSoftObjectPtr<UWorld> TitleMap;

	// The first start of the map and every retry open on a black screen, which stays for this time and then clears (spec Q-075 AC2).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Opening", meta = (ClampMin = 0.0, Units = "s"))
	float OpeningBlackSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Opening", meta = (ClampMin = 0.0, Units = "s"))
	float OpeningFadeSeconds = 0.f;

	// From the title button, of the result menu and of the pause menu, to black, where the title's map opens (spec Q-104).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Closing", meta = (ClampMin = 0.0, Units = "s"))
	float ClosingFadeSeconds = 0.f;
};
