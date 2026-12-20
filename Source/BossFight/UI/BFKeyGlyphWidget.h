#pragma once

#include "Blueprint/UserWidget.h"
#include "Fonts/SlateFontInfo.h"
#include "BFKeyGlyphWidget.generated.h"

class UImage;
class UTextBlock;
struct FBFKeyGlyph;

// One key of the controls guide: its label on its picture, or its label alone for a key written as text (WBP_KeyText has no Background).
UCLASS(Abstract)
class BOSSFIGHT_API UBFKeyGlyphWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetGlyph(const FBFKeyGlyph& Glyph);
	FText GetLabel() const;
	FSlateFontInfo GetLabelFont() const;
	bool HasPicture() const { return Background != nullptr; }

private:
	UPROPERTY(BlueprintReadOnly, Category = "Key Glyph", meta = (BindWidgetOptional, AllowPrivateAccess = true))
	TObjectPtr<UImage> Background;

	UPROPERTY(BlueprintReadOnly, Category = "Key Glyph", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UTextBlock> Label;
};
