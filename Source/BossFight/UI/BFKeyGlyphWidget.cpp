#include "UI/BFKeyGlyphWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "UI/BFControlsGuideRules.h"

void UBFKeyGlyphWidget::SetGlyph(const FBFKeyGlyph& Glyph)
{
	if (Background)
	{
		Background->SetBrush(Glyph.Brush);
	}
	if (Label)
	{
		Label->SetText(Glyph.Label);
	}
}

FText UBFKeyGlyphWidget::GetLabel() const
{
	return Label ? Label->GetText() : FText::GetEmpty();
}

FSlateFontInfo UBFKeyGlyphWidget::GetLabelFont() const
{
	return Label ? Label->GetFont() : FSlateFontInfo();
}

FSlateColor UBFKeyGlyphWidget::GetLabelColor() const
{
	return Label ? Label->GetColorAndOpacity() : FSlateColor();
}
