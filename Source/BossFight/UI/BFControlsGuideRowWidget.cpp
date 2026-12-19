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
	if (!GlyphClass)
	{
		return;
	}
	for (int32 Index = 0; Index < Glyphs.Num(); ++Index)
	{
		UBFKeyGlyphWidget* Glyph = CreateWidget<UBFKeyGlyphWidget>(this, GlyphClass);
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

TArray<FText> UBFControlsGuideRowWidget::GetKeyboardLabels() const
{
	return GetLabels(KeyboardKeys);
}

TArray<FText> UBFControlsGuideRowWidget::GetGamepadLabels() const
{
	return GetLabels(GamepadKeys);
}

TArray<FText> UBFControlsGuideRowWidget::GetLabels(const UPanelWidget* Panel)
{
	TArray<FText> Labels;
	for (int32 Index = 0; Panel && Index < Panel->GetChildrenCount(); ++Index)
	{
		if (const UBFKeyGlyphWidget* Glyph = Cast<UBFKeyGlyphWidget>(Panel->GetChildAt(Index)))
		{
			Labels.Add(Glyph->GetLabel());
		}
	}
	return Labels;
}
