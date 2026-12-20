#include "UI/BFKeyGlyphWidget.h"

#include "Components/Image.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "UI/BFControlsGuideRules.h"

void UBFKeyGlyphWidget::SetGlyph(const FBFKeyGlyph& Glyph)
{
	const bool bStretches = Glyph.Brush.GetDrawType() == ESlateBrushDrawType::Box;
	if (Background)
	{
		Background->SetBrush(Glyph.Brush);
		if (UOverlaySlot* PictureSlot = Cast<UOverlaySlot>(Background->Slot))
		{
			PictureSlot->SetHorizontalAlignment(bStretches ? HAlign_Fill : HAlign_Center);
			PictureSlot->SetVerticalAlignment(bStretches ? VAlign_Fill : VAlign_Center);
		}
	}
	if (Label)
	{
		Label->SetText(Glyph.Label);
		const bool bShown = Glyph.bShowLabel || !Background;
		Label->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		Label->SetRenderTranslation(Background ? Glyph.LabelOffset : FVector2D::ZeroVector);
		FSlateFontInfo Font = Label->GetFont();
		if (BuiltLabelSize == 0)
		{
			BuiltLabelSize = Font.Size;
		}
		const int32 Size = Background && Glyph.LabelSize > 0 ? Glyph.LabelSize : BuiltLabelSize;
		if (Font.Size != Size)
		{
			Font.Size = Size;
			Label->SetFont(Font);
		}
		if (UOverlaySlot* LabelSlot = Background ? Cast<UOverlaySlot>(Label->Slot) : nullptr)
		{
			LabelSlot->SetPadding(bStretches ? BoxLabelPadding : FMargin());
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

const UObject* UBFKeyGlyphWidget::GetPicture() const
{
	return Background ? Background->GetBrush().GetResourceObject() : nullptr;
}

bool UBFKeyGlyphWidget::IsLabelShown() const
{
	return Label && Label->GetVisibility() != ESlateVisibility::Collapsed && Label->GetVisibility() != ESlateVisibility::Hidden;
}
