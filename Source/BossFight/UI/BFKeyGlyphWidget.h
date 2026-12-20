#pragma once

#include "Blueprint/UserWidget.h"
#include "Fonts/SlateFontInfo.h"
#include "Layout/Margin.h"
#include "BFKeyGlyphWidget.generated.h"

class UImage;
class UTextBlock;
struct FBFKeyGlyph;

// One key of the controls guide: its label on its picture, or its label alone for a key written as text (WBP_KeyText has no Background).
// A picture drawn as an image keeps its size; one drawn as a box (the key cap) stretches with its label.
UCLASS(Abstract)
class BOSSFIGHT_API UBFKeyGlyphWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetGlyph(const FBFKeyGlyph& Glyph);
	FText GetLabel() const;
	FSlateFontInfo GetLabelFont() const;
	bool HasPicture() const { return Background != nullptr; }
	const UObject* GetPicture() const;
	bool IsLabelShown() const;

private:
	// Space between the label and the sides of a picture drawn as a box, so a long label keeps off the key cap's border.
	UPROPERTY(EditDefaultsOnly, Category = "Key Glyph")
	FMargin BoxLabelPadding;

	UPROPERTY(BlueprintReadOnly, Category = "Key Glyph", meta = (BindWidgetOptional, AllowPrivateAccess = true))
	TObjectPtr<UImage> Background;

	UPROPERTY(BlueprintReadOnly, Category = "Key Glyph", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UTextBlock> Label;

	// The label's size as the widget was built, kept so a glyph with its own size does not carry it to the next.
	int32 BuiltLabelSize = 0;
};
