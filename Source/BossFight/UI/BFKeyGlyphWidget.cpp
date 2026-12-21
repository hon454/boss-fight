#include "UI/BFKeyGlyphWidget.h"

#include "Components/Image.h"
#include "Components/OverlaySlot.h"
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
		// Only a label on a picture sits in an overlay; a key written as text has no picture to keep clear of.
		UOverlaySlot* LabelSlot = Cast<UOverlaySlot>(Label->Slot);
		if (!bLabelStyleRead)
		{
			LabelFont = Label->GetFont();
			LabelPadding = LabelSlot ? LabelSlot->GetPadding() : FMargin();
			bLabelStyleRead = true;
		}
		Label->SetText(Glyph.Label);
		FSlateFontInfo Font = LabelFont;
		if (Glyph.LabelSize > 0.f)
		{
			Font.Size = Glyph.LabelSize;
		}
		Label->SetFont(Font);
		if (LabelSlot)
		{
			LabelSlot->SetPadding(LabelPadding + Glyph.LabelInset);
		}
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
