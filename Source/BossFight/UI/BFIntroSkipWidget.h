#pragma once

#include "Blueprint/UserWidget.h"
#include "BFIntroSkipWidget.generated.h"

class UBFKeyGlyphWidget;
class UTextBlock;
struct FBFKeyGlyph;

// The line in the corner of the boss intro: the key that skips it, for the device in use, and the word Skip.
UCLASS(Abstract)
class BOSSFIGHT_API UBFIntroSkipWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetKey(const FBFKeyGlyph& Glyph);
	// The label of the key that shows.
	FText GetKeyLabel() const;
	bool ShowsPicture() const;

private:
	// A gamepad button on its picture.
	UPROPERTY(BlueprintReadOnly, Category = "Intro Skip", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UBFKeyGlyphWidget> PictureKey;

	// A keyboard key written as text.
	UPROPERTY(BlueprintReadOnly, Category = "Intro Skip", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UBFKeyGlyphWidget> TextKey;

	UPROPERTY(BlueprintReadOnly, Category = "Intro Skip", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UTextBlock> SkipText;
};
