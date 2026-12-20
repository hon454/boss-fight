#include "UI/BFControlsGuideRowWidget.h"

#include "Blueprint/WidgetTree.h"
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
	const FBFKeyGlyph* Previous = nullptr;
	for (const FBFKeyGlyph& Each : Glyphs)
	{
		const TSubclassOf<UBFKeyGlyphWidget> Class = Each.bTextOnly ? TextKeyClass : GlyphClass;
		UBFKeyGlyphWidget* Glyph = Class ? CreateWidget<UBFKeyGlyphWidget>(this, Class) : nullptr;
		if (!Glyph)
		{
			continue;
		}
		Glyph->SetGlyph(Each);
		if (Previous && BFControlsGuideRules::SeparatesKeys(*Previous, Each) && !KeySeparator.IsEmpty() && WidgetTree)
		{
			UTextBlock* Separator = WidgetTree->ConstructWidget<UTextBlock>();
			Separator->SetText(KeySeparator);
			Separator->SetFont(Glyph->GetLabelFont());
			Separator->SetColorAndOpacity(Glyph->GetLabelColor());
			AddKey(Panel, Separator, false);
		}
		AddKey(Panel, Glyph, Previous == nullptr);
		Previous = &Each;
	}
}

void UBFControlsGuideRowWidget::AddKey(UPanelWidget* Panel, UWidget* Key, bool bFirst)
{
	if (UHorizontalBoxSlot* KeySlot = Cast<UHorizontalBoxSlot>(Panel->AddChild(Key)))
	{
		KeySlot->SetPadding(FMargin(bFirst ? 0.f : KeySpacing, 0.f, 0.f, 0.f));
		KeySlot->SetVerticalAlignment(VAlign_Center);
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

TArray<const UBFKeyGlyphWidget*> UBFControlsGuideRowWidget::GetKeyboardGlyphs() const
{
	return GetGlyphs(KeyboardKeys);
}

TArray<const UBFKeyGlyphWidget*> UBFControlsGuideRowWidget::GetGamepadGlyphs() const
{
	return GetGlyphs(GamepadKeys);
}

TArray<const UTextBlock*> UBFControlsGuideRowWidget::GetKeyboardSeparators() const
{
	return GetSeparators(KeyboardKeys);
}

TArray<const UTextBlock*> UBFControlsGuideRowWidget::GetGamepadSeparators() const
{
	return GetSeparators(GamepadKeys);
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

TArray<const UTextBlock*> UBFControlsGuideRowWidget::GetSeparators(const UPanelWidget* Panel)
{
	// The keys are user widgets; a separator is the only text block placed straight in the column.
	TArray<const UTextBlock*> Separators;
	for (int32 Index = 0; Panel && Index < Panel->GetChildrenCount(); ++Index)
	{
		if (const UTextBlock* Separator = Cast<UTextBlock>(Panel->GetChildAt(Index)))
		{
			Separators.Add(Separator);
		}
	}
	return Separators;
}
