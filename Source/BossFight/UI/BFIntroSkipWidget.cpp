#include "UI/BFIntroSkipWidget.h"

#include "Components/TextBlock.h"
#include "UI/BFControlsGuideRules.h"
#include "UI/BFKeyGlyphWidget.h"

void UBFIntroSkipWidget::SetKey(const FBFKeyGlyph& Glyph)
{
	UBFKeyGlyphWidget* Shown = Glyph.bTextOnly ? TextKey : PictureKey;
	FBFKeyGlyph Sized = Glyph;
	if (Glyph.bTextOnly)
	{
		// A key written as text reads as one line with the word after it.
		Sized.LabelSize = SkipText->GetFont().Size;
	}
	Shown->SetGlyph(Sized);
	PictureKey->SetVisibility(Shown == PictureKey ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	TextKey->SetVisibility(Shown == TextKey ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

FText UBFIntroSkipWidget::GetKeyLabel() const
{
	return (ShowsPicture() ? PictureKey : TextKey)->GetLabel();
}

bool UBFIntroSkipWidget::ShowsPicture() const
{
	return PictureKey->GetVisibility() != ESlateVisibility::Collapsed;
}
