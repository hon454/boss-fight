#include "UI/BFControlsGuideRowWidget.h"

#include "Components/HorizontalBoxSlot.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "UI/BFControlsGuideRules.h"
#include "UI/BFKeyGlyphWidget.h"

void UBFControlsGuideRowWidget::SetRow(const FBFControlsGuideRowView& Row)
{
	if (ActionText)
	{
		ActionText->SetText(Row.ActionName);
	}
	FillKeys(KeyboardKeys, Row.KeyboardKeys);
	FillKeys(GamepadKeys, Row.GamepadKeys);
}

void UBFControlsGuideRowWidget::FillKeys(UPanelWidget* Panel, TConstArrayView<FBFKeyGlyph> Glyphs)
{
	if (!Panel)
	{
		return;
	}
	Panel->ClearChildren();
	for (int32 Index = 0; Index < Glyphs.Num(); ++Index)
	{
		const TSubclassOf<UBFKeyGlyphWidget> Class = Glyphs[Index].bTextOnly ? TextKeyClass : GlyphClass;
		UBFKeyGlyphWidget* Glyph = Class ? CreateWidget<UBFKeyGlyphWidget>(this, Class) : nullptr;
		if (!Glyph)
		{
			continue;
		}
		Glyph->SetGlyph(Glyphs[Index]);
		if (UHorizontalBoxSlot* KeySlot = Cast<UHorizontalBoxSlot>(Panel->AddChild(Glyph)))
		{
			KeySlot->SetPadding(FMargin(Index > 0 ? KeySpacing : 0.f, 0.f, 0.f, 0.f));
			KeySlot->SetVerticalAlignment(VAlign_Center);
		}
	}
}

FText UBFControlsGuideRowWidget::GetActionName() const
{
	return ActionText ? ActionText->GetText() : FText::GetEmpty();
}

FSlateFontInfo UBFControlsGuideRowWidget::GetActionFont() const
{
	return ActionText ? ActionText->GetFont() : FSlateFontInfo();
}

TArray<FText> UBFControlsGuideRowWidget::GetKeyboardLabels() const
{
	return GetLabels(KeyboardKeys);
}

TArray<FText> UBFControlsGuideRowWidget::GetGamepadLabels() const
{
	return GetLabels(GamepadKeys);
}

TArray<const UBFKeyGlyphWidget*> UBFControlsGuideRowWidget::GetKeyboardGlyphs() const
{
	return GetGlyphs(KeyboardKeys);
}

TArray<const UBFKeyGlyphWidget*> UBFControlsGuideRowWidget::GetGamepadGlyphs() const
{
	return GetGlyphs(GamepadKeys);
}

TArray<FText> UBFControlsGuideRowWidget::GetLabels(const UPanelWidget* Panel)
{
	TArray<FText> Labels;
	for (const UBFKeyGlyphWidget* Glyph : GetGlyphs(Panel))
	{
		Labels.Add(Glyph->GetLabel());
	}
	return Labels;
}

TArray<const UBFKeyGlyphWidget*> UBFControlsGuideRowWidget::GetGlyphs(const UPanelWidget* Panel)
{
	TArray<const UBFKeyGlyphWidget*> Glyphs;
	for (int32 Index = 0; Panel && Index < Panel->GetChildrenCount(); ++Index)
	{
		if (const UBFKeyGlyphWidget* Glyph = Cast<UBFKeyGlyphWidget>(Panel->GetChildAt(Index)))
		{
			Glyphs.Add(Glyph);
		}
	}
	return Glyphs;
}
