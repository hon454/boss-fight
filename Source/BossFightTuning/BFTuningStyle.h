#pragma once

#include "Styling/SlateTypes.h"

// The look the user chose (context/out/q059/designs, D2): a dark, slightly transparent window with orange for what is changed.
struct FBFTuningStyle
{
	static const FBFTuningStyle& Get();

	FSlateBrush Window;
	FSlateBrush Tag;
	FSlateBrush Line;
	FTextBlockStyle Text;
	FTextBlockStyle Title;
	FTextBlockStyle Small;
	FButtonStyle Button;
	FButtonStyle ButtonOn;
	// A switch that is off, next to one that is on.
	FButtonStyle ButtonOff;
	FButtonStyle ButtonAccent;
	FButtonStyle ButtonDanger;
	FButtonStyle ButtonBare;
	FButtonStyle Revert;
	FSpinBoxStyle Number;
	FComboBoxStyle Dropdown;
	FEditableTextBoxStyle Field;
	FTableRowStyle Row;
	// A line of an open dropdown.
	FTableRowStyle Option;
	FCheckBoxStyle Check;

	FLinearColor Bright;
	FLinearColor Dim;
	FLinearColor Accent;
	FLinearColor Fill;
	FLinearColor FillChanged;

private:
	FBFTuningStyle();
};
