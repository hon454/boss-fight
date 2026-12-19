#pragma once

#include "Blueprint/UserWidget.h"
#include "BFKeyGlyphWidget.generated.h"

class UImage;
class UTextBlock;
struct FBFKeyGlyph;

// One key of the controls guide: its label on its picture.
UCLASS(Abstract)
class BOSSFIGHT_API UBFKeyGlyphWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetGlyph(const FBFKeyGlyph& Glyph);
	FText GetLabel() const;

private:
	UPROPERTY(BlueprintReadOnly, Category = "Key Glyph", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UImage> Background;

	UPROPERTY(BlueprintReadOnly, Category = "Key Glyph", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UTextBlock> Label;
};
