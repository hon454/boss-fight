#include "BFTuningStyle.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/CoreStyle.h"

namespace
{
	FLinearColor Hex(const TCHAR* Color, float Opacity = 1.f)
	{
		return FLinearColor::FromSRGBColor(FColor::FromHex(Color)).CopyWithNewOpacity(Opacity);
	}

	FButtonStyle MakeButton(const FLinearColor& Fill, const FLinearColor& Hovered, const FLinearColor& Outline, const FLinearColor& Text)
	{
		return FButtonStyle()
			.SetNormal(FSlateRoundedBoxBrush(Fill, 2.f, Outline, 1.f))
			.SetHovered(FSlateRoundedBoxBrush(Hovered, 2.f, Outline, 1.f))
			.SetPressed(FSlateRoundedBoxBrush(Hovered, 2.f, Outline, 1.f))
			.SetDisabled(FSlateRoundedBoxBrush(Fill, 2.f, Outline, 1.f))
			.SetNormalForeground(Text)
			.SetHoveredForeground(Text)
			.SetPressedForeground(Text)
			.SetDisabledForeground(Text.CopyWithNewOpacity(0.5f))
			.SetNormalPadding(FMargin(8.f, 3.f))
			.SetPressedPadding(FMargin(8.f, 3.f));
	}
}

const FBFTuningStyle& FBFTuningStyle::Get()
{
	static const FBFTuningStyle Style;
	return Style;
}

FBFTuningStyle::FBFTuningStyle()
	: Bright(Hex(TEXT("F2EFEA")))
	, Dim(Hex(TEXT("9A948C")))
	, Accent(Hex(TEXT("FFA657")))
	, Fill(Hex(TEXT("4A4641")))
	, FillChanged(Hex(TEXT("C4702A")))
{
	const FLinearColor Black = Hex(TEXT("0B0B0A"));
	const FLinearColor Dark = Hex(TEXT("2A2826"));
	const FLinearColor Edge = Hex(TEXT("4A4641"));
	const FLinearColor White = Hex(TEXT("ECE8E1"));
	const FLinearColor Ink = Hex(TEXT("171614"));

	Window = FSlateRoundedBoxBrush(Hex(TEXT("171614"), 0.93f), 2.f, Edge, 1.f);
	Tag = FSlateRoundedBoxBrush(Hex(TEXT("3A2712")), 8.f, Accent, 1.f);
	Line = FSlateColorBrush(Edge);

	Text = FCoreStyle::Get().GetWidgetStyle<FTextBlockStyle>("NormalText");
	Text.SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 10));
	Text.SetColorAndOpacity(FSlateColor::UseForeground());
	Title = Text;
	Title.SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 11));
	Small = Text;
	Small.SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 8));

	Button = MakeButton(Dark, Edge, Edge, Bright);
	ButtonOn = MakeButton(White, White, White, Ink);
	ButtonOff = MakeButton(Dark, Edge, Edge, Dim);
	ButtonAccent = MakeButton(Accent, Hex(TEXT("FFBC80")), Accent, Ink);
	ButtonDanger = MakeButton(Hex(TEXT("3A1B18")), Hex(TEXT("5A2621")), Hex(TEXT("A5453A")), Hex(TEXT("FF9A8C")));
	ButtonBare = MakeButton(FLinearColor::Transparent, Dark, FLinearColor::Transparent, Bright);
	Revert = MakeButton(FLinearColor::Transparent, Dark, FLinearColor::Transparent, Accent);
	Revert.SetNormalPadding(FMargin(3.f, 1.f)).SetPressedPadding(FMargin(3.f, 1.f));

	Number = FSpinBoxStyle()
		.SetBackgroundBrush(FSlateRoundedBoxBrush(Black, 2.f, Edge, 1.f))
		.SetHoveredBackgroundBrush(FSlateRoundedBoxBrush(Black, 2.f, Dim, 1.f))
		.SetActiveBackgroundBrush(FSlateRoundedBoxBrush(Black, 2.f, White, 1.f))
		.SetActiveFillBrush(FSlateRoundedBoxBrush(Fill, 2.f))
		.SetHoveredFillBrush(FSlateRoundedBoxBrush(Fill, 2.f))
		.SetInactiveFillBrush(FSlateRoundedBoxBrush(Fill, 2.f))
		.SetArrowsImage(FSlateNoResource())
		.SetForegroundColor(Bright)
		.SetTextPadding(FMargin(6.f, 2.f));

	Dropdown = FCoreStyle::Get().GetWidgetStyle<FComboBoxStyle>("ComboBox");
	Dropdown.ComboButtonStyle.ButtonStyle = MakeButton(Black, Black, Edge, Bright);
	Dropdown.ComboButtonStyle.ButtonStyle.SetNormalPadding(FMargin(6.f, 1.f)).SetPressedPadding(FMargin(6.f, 1.f));
	Dropdown.ComboButtonStyle.SetMenuBorderBrush(FSlateRoundedBoxBrush(Black, 2.f, Dim, 1.f));
	Dropdown.ComboButtonStyle.SetMenuBorderPadding(FMargin(1.f));

	Field = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
	Field.SetTextStyle(Text);
	Field.SetBackgroundImageNormal(FSlateRoundedBoxBrush(Black, 2.f, Edge, 1.f));
	Field.SetBackgroundImageHovered(FSlateRoundedBoxBrush(Black, 2.f, Dim, 1.f));
	Field.SetBackgroundImageFocused(FSlateRoundedBoxBrush(Black, 2.f, White, 1.f));
	Field.SetForegroundColor(Bright);
	Field.SetFocusedForegroundColor(Bright);
	Field.SetPadding(FMargin(8.f, 4.f));

	Check = FCoreStyle::Get().GetWidgetStyle<FCheckBoxStyle>("Checkbox");
	for (FSlateBrush* Brush : { &Check.CheckedImage, &Check.CheckedHoveredImage, &Check.CheckedPressedImage })
	{
		Brush->TintColor = Bright;
	}

	Row = FCoreStyle::Get().GetWidgetStyle<FTableRowStyle>("TableView.Row");
	const FSlateNoResource None;
	Row.SetEvenRowBackgroundBrush(None).SetOddRowBackgroundBrush(None);
	Row.SetEvenRowBackgroundHoveredBrush(FSlateColorBrush(Dark)).SetOddRowBackgroundHoveredBrush(FSlateColorBrush(Dark));
	Row.SetTextColor(Bright);

	Option = Row;
	const FSlateColorBrush Chosen(White);
	Option.SetActiveBrush(Chosen).SetActiveHoveredBrush(Chosen).SetInactiveBrush(Chosen).SetInactiveHoveredBrush(Chosen);
	Option.SetSelectedTextColor(Ink);
}
