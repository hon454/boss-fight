#pragma once

#include "BFTuningCatalog.h"

class SWidget;
class UBFTuningSubsystem;

// The controls of the panel that keep a state of their own. SlateIM has no box with a slider range apart from the limits, no unit and
// no dropdown that follows a value changed elsewhere, so the panel makes these once and hands them to SlateIM each frame.
namespace BFTuningWidgets
{
	struct FBFNumberBox
	{
		TFunction<double()> Get;
		TFunction<void(double)> Set;
		TFunction<bool()> IsChanged = [] { return false; };
		TFunction<FText(double)> Format;
		// Read each frame: the maximum of HP can change while the box is up.
		TFunction<TOptional<FVector2d>()> GetSliderRange;
		TOptional<double> Min;
		double Step = 0.0;
		FText Name;
	};

	TSharedRef<SWidget> MakeNumberBox(const FBFNumberBox& Box);
	TSharedRef<SWidget> MakeDropdown(TArray<FString> Items, TFunction<int32()> Get, TFunction<void(int32)> Set, TFunction<bool()> IsChanged = [] { return false; });
	// The control for the kind of the value. A read only value is a text.
	TSharedRef<SWidget> MakeControl(UBFTuningSubsystem& Tuning, const FBFTuningEntry& Entry);
	// The original while it differs, the control, and the button that reverts.
	TSharedRef<SWidget> MakeValue(UBFTuningSubsystem& Tuning, const FBFTuningEntry& Entry, float Width);
	// A line of the search window: pin, name, asset, timing, value.
	TSharedRef<SWidget> MakeRow(UBFTuningSubsystem& Tuning, const FBFTuningEntry& Entry, float ValueWidth);

	FText FormatWithUnit(const FBFTuningEntry& Entry, double Number);
	FText FormatOriginal(const FBFTuningEntry& Entry, const FBFTuningValue& Value);
	FString DescribeSource(const FBFTuningEntry& Entry);
}
