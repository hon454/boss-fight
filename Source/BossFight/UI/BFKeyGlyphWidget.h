#pragma once

#include "Blueprint/UserWidget.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateColor.h"
#include "BFKeyGlyphWidget.generated.h"

class UImage;
class UTextBlock;
struct FBFKeyGlyph;

// One key of the controls guide: a gamepad button's label on its picture, or a keyboard or mouse key's label alone, written as text
// (WBP_KeyText has no Background).
UCLASS(Abstract)
class BOSSFIGHT_API UBFKeyGlyphWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetGlyph(const FBFKeyGlyph& Glyph);
	FText GetLabel() const;
	FSlateFontInfo GetLabelFont() const;
	FSlateColor GetLabelColor() const;
	bool HasPicture() const { return Background != nullptr; }

private:
	UPROPERTY(BlueprintReadOnly, Category = "Key Glyph", meta = (BindWidgetOptional, AllowPrivateAccess = true))
	TObjectPtr<UImage> Background;

	UPROPERTY(BlueprintReadOnly, Category = "Key Glyph", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UTextBlock> Label;
};
