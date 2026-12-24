#include "BFTuningWidgets.h"

#include "BFTuningApply.h"
#include "BFTuningSession.h"
#include "BFTuningStyle.h"
#include "BFTuningSubsystem.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	FString GetUnitName(const FBFTuningEntry& Entry)
	{
		static const TMap<FString, const TCHAR*> Names = { { TEXT("s"), TEXT("초") }, { TEXT("deg"), TEXT("°") }, { TEXT("deg/s"), TEXT("°/초") }, { TEXT("cm/s"), TEXT("cm/초") },
			{ TEXT("CentimetersPerSecond"), TEXT("cm/초") }, { TEXT("Percent"), TEXT("%") }, { TEXT("x"), TEXT("배") } };
		if (Entry.Property.EndsWith(TEXT("PlayRate")))
		{
			return TEXT("배");
		}
		// The class says its units only in the editor.
		if (Entry.Unit.IsEmpty() && Entry.Property.Contains(TEXT("Seconds")))
		{
			return TEXT("초");
		}
		const TCHAR* const* Name = Names.Find(Entry.Unit);
		return Name ? *Name : Entry.Unit;
	}

	// The spin box counts in units that are this many times smaller than those of the value.
	struct FScaledNumbers : TDefaultNumericTypeInterface<double>
	{
		explicit FScaledNumbers(double InScale) : Scale(InScale) {}
		virtual FString ToString(const double& Value) const override { return BFTuningRules::FormatNumber(Value / Scale); }
		virtual TOptional<double> FromString(const FString& Text, const double& Existing) override
		{
			const TOptional<double> Value = TDefaultNumericTypeInterface<double>::FromString(Text, Existing / Scale);
			return Value ? *Value * Scale : TOptional<double>();
		}

		double Scale;
	};

	class SBFNumberBox : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SBFNumberBox) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, const BFTuningWidgets::FBFNumberBox& InBox)
		{
			const FBFTuningStyle& Look = FBFTuningStyle::Get();
			Box = InBox;
			BoxStyle = Look.Number;
			// A spin box moves ten times slower than the mouse where its range is 10 or less.
			const TOptional<FVector2d> Limits = Box.GetSliderRange();
			while (Limits && Limits->Y > Limits->X && (Limits->Y - Limits->X) * Scale <= 10.0)
			{
				// A power of two takes nothing away from the number.
				Scale *= 2.0;
			}
			ChildSlot
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SSpinBox<double>)
					.Style(&BoxStyle)
					.Font(Look.Text.Font)
					.Justification(ETextJustify::Right)
					.EnableWheel(false)
					.EnableSlider(Limits.IsSet())
					.MinValue(Box.Min ? *Box.Min * Scale : TOptional<double>())
					.MaxValue(TOptional<double>())
					.MinSliderValue_Lambda([this] { const TOptional<FVector2d> Range = Box.GetSliderRange(); return Range ? Range->X * Scale : TOptional<double>(); })
					.MaxSliderValue_Lambda([this] { const TOptional<FVector2d> Range = Box.GetSliderRange(); return Range ? Range->Y * Scale : TOptional<double>(); })
					.Delta(Box.Step * Scale)
					.TypeInterface(MakeShared<FScaledNumbers>(Scale))
					.Value_Lambda([this] { return Box.Get() * Scale; })
					.OnValueChanged_Lambda([this](double Number) { Box.Set(Number / Scale); })
					.OnGetDisplayValue_Lambda([this](double Number) { return TOptional<FText>(Box.Format(Number / Scale)); })
					.OnEditEditableText_Lambda([this](double Number) { return TOptional<FText>(FText::FromString(BFTuningRules::FormatNumber(Number / Scale))); })
				]
				+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(5.f, 0.f)
				[
					SNew(STextBlock).Visibility(EVisibility::HitTestInvisible).TextStyle(&Look.Small).ColorAndOpacity(Look.Dim).Text(Box.Name)
				]
			];
		}

		// The fill's color is part of the style, which a spin box takes once. The box looks at this widget's own copy.
		virtual void Tick(const FGeometry&, const double, const float) override
		{
			const FLinearColor Fill = Box.IsChanged() ? FBFTuningStyle::Get().FillChanged : FBFTuningStyle::Get().Fill;
			if (BoxStyle.InactiveFillBrush.TintColor != FSlateColor(Fill))
			{
				for (FSlateBrush* Brush : { &BoxStyle.ActiveFillBrush, &BoxStyle.HoveredFillBrush, &BoxStyle.InactiveFillBrush })
				{
					Brush->TintColor = Fill;
				}
				Invalidate(EInvalidateWidgetReason::Paint);
			}
		}

	private:
		BFTuningWidgets::FBFNumberBox Box;
		FSpinBoxStyle BoxStyle;
		double Scale = 1.0;
	};

	double ReadComponent(const FBFTuningEntry& Entry, int32 Index)
	{
		FBFTuningValue Value;
		Entry.Read(Value);
		return Value.Get(Index);
	}

	void WriteComponent(const TWeakObjectPtr<UBFTuningSubsystem>& Tuning, const FBFTuningEntry& Entry, int32 Index, double Number)
	{
		FBFTuningValue Value;
		if (Tuning.IsValid() && Entry.Read(Value) && Value.Numbers.IsValidIndex(Index))
		{
			Value.Numbers[Index] = Number;
			Tuning->GetSession().Set(Entry, Value);
		}
	}

	TSharedRef<SWidget> MakeEntryNumberBox(UBFTuningSubsystem& Tuning, const FBFTuningEntry& Entry, int32 Index)
	{
		const double Original = Tuning.GetSession().GetOriginal(Entry).Get(Index);
		const bool bColor = Entry.Kind == EBFTuningKind::Numbers && Entry.Components.Num() == 4;
		BFTuningWidgets::FBFNumberBox Box;
		Box.Get = [Entry, Index] { return ReadComponent(Entry, Index); };
		Box.Set = [Weak = TWeakObjectPtr<UBFTuningSubsystem>(&Tuning), Entry, Index](double Number) { WriteComponent(Weak, Entry, Index, Number); };
		Box.IsChanged = [Weak = TWeakObjectPtr<UBFTuningSubsystem>(&Tuning), Id = Entry.GetId()] { return Weak.IsValid() && Weak->GetSession().Find(Id) != nullptr; };
		Box.Format = [Entry](double Number) { return BFTuningWidgets::FormatWithUnit(Entry, Number); };
		Box.GetSliderRange = [Range = BFTuningRules::GetSliderRange(Entry.Min, Entry.Max, bColor && Original == 0.0 ? 0.5 : Original)] { return Range; };
		Box.Min = Entry.Min;
		Box.Step = BFTuningRules::GetStep(Original, Entry.Kind == EBFTuningKind::Integer);
		if (Entry.Kind == EBFTuningKind::Numbers)
		{
			Box.Name = FText::FromString(Entry.Components[Index]->GetName().Left(1));
		}
		return BFTuningWidgets::MakeNumberBox(Box);
	}
}

namespace BFTuningWidgets
{
	FText FormatWithUnit(const FBFTuningEntry& Entry, double Number)
	{
		// One digit below the step: the rest of a number like 671.33337 says nothing here. The JSON has it all.
		FNumberFormattingOptions Options;
		const double Step = BFTuningRules::GetStep(Number, Entry.Kind == EBFTuningKind::Integer);
		Options.MaximumFractionalDigits = Step > 0.0 ? FMath::Clamp(1 - FMath::FloorToInt(FMath::LogX(10.0, Step)), 0, 6) : 0;
		const FString Unit = Entry.Kind == EBFTuningKind::Numbers ? FString() : GetUnitName(Entry);
		const FText Text = FText::AsNumber(Number == 0.0 ? 0.0 : Number, &Options);
		return Unit.IsEmpty() ? Text : FText::FromString(Text.ToString() + TEXT(" ") + Unit);
	}

	FText FormatOriginal(const FBFTuningEntry& Entry, const FBFTuningValue& Value)
	{
		return Entry.Kind == EBFTuningKind::Number ? FormatWithUnit(Entry, Value.Get()) : FText::FromString(BFTuningRules::FormatValue(Entry, Value));
	}

	FString DescribeSource(const FBFTuningEntry& Entry)
	{
		return Entry.GetAssetName() + TEXT(" · ") + Entry.Property;
	}

	TSharedRef<SWidget> MakeNumberBox(const FBFNumberBox& Box)
	{
		return SNew(SBFNumberBox, Box);
	}

	TSharedRef<SWidget> MakeDropdown(TArray<FString> Items, TFunction<int32()> Get, TFunction<void(int32)> Set, TFunction<bool()> IsChanged)
	{
		using FItem = TSharedPtr<FString>;
		const FBFTuningStyle& Style = FBFTuningStyle::Get();
		// The combo box looks at a list that lives as long as its callbacks.
		const TSharedRef<TArray<FItem>> Source = MakeShared<TArray<FItem>>();
		for (const FString& Item : Items)
		{
			Source->Add(MakeShared<FString>(Item));
		}
		const TSharedRef<TWeakPtr<SComboBox<FItem>>> Box = MakeShared<TWeakPtr<SComboBox<FItem>>>();
		const TSharedRef<SComboBox<FItem>> Dropdown = SNew(SComboBox<FItem>)
			.ComboBoxStyle(&Style.Dropdown)
			.ItemStyle(&Style.Option)
			.OptionsSource(&Source.Get())
			.OnGenerateWidget_Lambda([&Style](FItem Item)
			{
				return SNew(SBox).Padding(6.f, 2.f)
				[
					SNew(STextBlock).TextStyle(&Style.Text).ColorAndOpacity(FSlateColor::UseForeground()).Text(FText::FromString(*Item))
				];
			})
			.OnComboBoxOpening_Lambda([Source, Get, Box]
			{
				const int32 Index = Get();
				Box->Pin()->SetSelectedItem(Source->IsValidIndex(Index) ? (*Source)[Index] : FItem());
			})
			.OnSelectionChanged_Lambda([Source, Set](FItem Item, ESelectInfo::Type Why)
			{
				if (Item && Why != ESelectInfo::Direct)
				{
					Set(Source->IndexOfByKey(Item));
				}
			})
			[
				SNew(STextBlock)
				.TextStyle(&Style.Text)
				.ColorAndOpacity_Lambda([&Style, IsChanged] { return IsChanged() ? Style.Accent : Style.Bright; })
				.Text_Lambda([Source, Get] { const int32 Index = Get(); return Source->IsValidIndex(Index) ? FText::FromString(*(*Source)[Index]) : FText::GetEmpty(); })
			];
		*Box = Dropdown;
		return Dropdown;
	}

	TSharedRef<SWidget> MakeControl(UBFTuningSubsystem& Tuning, const FBFTuningEntry& Entry)
	{
		const FBFTuningStyle& Style = FBFTuningStyle::Get();
		const TWeakObjectPtr<UBFTuningSubsystem> Weak(&Tuning);
		if (!Entry.CanTune())
		{
			FBFTuningValue Value;
			Entry.Read(Value);
			const FString Text = BFTuningRules::FormatValue(Entry, Value);
			return SNew(STextBlock).TextStyle(&Style.Text).ColorAndOpacity(Style.Dim).Justification(ETextJustify::Right).Text(FText::FromString(Text)).ToolTipText(FText::FromString(Text))
				.OverflowPolicy(ETextOverflowPolicy::Ellipsis);
		}
		switch (Entry.Kind)
		{
		case EBFTuningKind::Bool:
			return SNew(SBox).HAlign(HAlign_Right)
			[
				SNew(SCheckBox)
				.Style(&Style.Check)
				.IsChecked_Lambda([Entry] { return ReadComponent(Entry, 0) != 0.0 ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged_Lambda([Weak, Entry](ECheckBoxState State) { WriteComponent(Weak, Entry, 0, State == ECheckBoxState::Checked ? 1.0 : 0.0); })
			];
		case EBFTuningKind::Enum:
		{
			TArray<FString> Items;
			TArray<int64> Values;
			for (int32 Index = 0; Index < Entry.Enum->NumEnums(); ++Index)
			{
				if (Entry.Enum->GetNameStringByIndex(Index).EndsWith(TEXT("MAX")))
				{
					continue;
				}
				Values.Add(Entry.Enum->GetValueByIndex(Index));
				Items.Add(BFTuningCatalog::GetEnumName(*Entry.Enum, Values.Last()));
			}
			return MakeDropdown(Items, [Entry, Values] { return Values.IndexOfByKey(static_cast<int64>(ReadComponent(Entry, 0))); },
				[Weak, Entry, Values](int32 Index) { WriteComponent(Weak, Entry, 0, static_cast<double>(Values[Index])); },
				[Weak, Id = Entry.GetId()] { return Weak.IsValid() && Weak->GetSession().Find(Id) != nullptr; });
		}
		case EBFTuningKind::Numbers:
		{
			const TSharedRef<SHorizontalBox> Boxes = SNew(SHorizontalBox);
			for (int32 Index = 0; Index < Entry.Components.Num(); ++Index)
			{
				Boxes->AddSlot().Padding(Index == 0 ? 0.f : 3.f, 0.f, 0.f, 0.f)
				[
					MakeEntryNumberBox(Tuning, Entry, Index)
				];
			}
			return Boxes;
		}
		default:
			return MakeEntryNumberBox(Tuning, Entry, 0);
		}
	}

	TSharedRef<SWidget> MakeValue(UBFTuningSubsystem& Tuning, const FBFTuningEntry& Entry, float Width)
	{
		const FBFTuningStyle& Style = FBFTuningStyle::Get();
		const TWeakObjectPtr<UBFTuningSubsystem> Weak(&Tuning);
		const FString Id = Entry.GetId();
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6.f, 0.f)
			[
				SNew(STextBlock).TextStyle(&Style.Small).ColorAndOpacity(Style.Dim)
				.Text_Lambda([Weak, Id, Entry]
				{
					const FBFTuningChange* Change = Weak.IsValid() ? Weak->GetSession().Find(Id) : nullptr;
					return Change ? BFTuningWidgets::FormatOriginal(Entry, Change->From) : FText::GetEmpty();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(Width)
				[
					MakeControl(Tuning, Entry)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f, 0.f, 0.f)
			[
				SNew(SBox).WidthOverride(24.f)
				[
					SNew(SButton)
					.ButtonStyle(&Style.Revert)
					.ContentPadding(FMargin(0.f))
					.HAlign(HAlign_Center)
					.Visibility_Lambda([Weak, Id] { return Weak.IsValid() && Weak->GetSession().Find(Id) ? EVisibility::Visible : EVisibility::Hidden; })
					.ToolTipText(FText::FromString(TEXT("원래 값으로 되돌린다")))
					.OnClicked_Lambda([Weak, Id] { Weak->GetSession().Revert(Id); return FReply::Handled(); })
					[
						SNew(STextBlock).TextStyle(&Style.Text).Text(FText::FromString(TEXT("↺")))
					]
				]
			];
	}

	TSharedRef<SWidget> MakeRow(UBFTuningSubsystem& Tuning, const FBFTuningEntry& Entry, float ValueWidth)
	{
		const FBFTuningStyle& Style = FBFTuningStyle::Get();
		const TWeakObjectPtr<UBFTuningSubsystem> Weak(&Tuning);
		const FString Id = Entry.GetId();
		const auto IsPinned = [Weak, Id] { return Weak.IsValid() && Weak->IsPinned(Id); };
		const auto IsChanged = [Weak, Id] { return Weak.IsValid() && Weak->GetSession().Find(Id) != nullptr; };
		const auto MakePin = [&](const FButtonStyle& ButtonStyle, const TCHAR* Text, bool bShownWhenPinned)
		{
			return SNew(SButton)
				.ButtonStyle(&ButtonStyle)
				.HAlign(HAlign_Center)
				.Visibility_Lambda([IsPinned, bShownWhenPinned] { return IsPinned() == bShownWhenPinned ? EVisibility::Visible : EVisibility::Collapsed; })
				.OnClicked_Lambda([Weak, Id, bShownWhenPinned] { Weak->SetPinned(Id, !bShownWhenPinned); return FReply::Handled(); })
				[
					SNew(STextBlock).TextStyle(&Style.Small).Text(FText::FromString(Text))
				];
		};
		const auto GetNote = [Entry] { const FString Override = BFTuningApply::FindOverride(Entry); return Override.IsEmpty() ? Entry.Note : Override; };
		const FString Detail = Entry.CanTune() || Entry.Timing == EBFTuningTiming::Never ? FString::Printf(TEXT("[%s]   %s"), BFTuningCatalog::GetName(Entry.Timing), *Entry.Property) : Entry.Property;

		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(48.f)
				[
					!Entry.CanTune() ? SNullWidget::NullWidget : StaticCastSharedRef<SWidget>(SNew(SHorizontalBox)
						+ SHorizontalBox::Slot() [ MakePin(Style.ButtonOn, TEXT("꽂음"), true) ]
						+ SHorizontalBox::Slot() [ MakePin(Style.Button, TEXT("꽂기"), false) ])
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(8.f, 0.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(STextBlock).TextStyle(&Style.Text).Text(FText::FromString(Entry.Label))
						.ColorAndOpacity_Lambda([&Style, IsChanged] { return IsChanged() ? Style.Accent : Style.Bright; })
					]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(6.f, 1.f, 0.f, 0.f)
					[
						SNew(STextBlock).TextStyle(&Style.Small).ColorAndOpacity(Style.Dim).Text(FText::FromString(Detail)).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).TextStyle(&Style.Small).ColorAndOpacity(Style.Accent)
					.Visibility_Lambda([GetNote] { return GetNote().IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
					.Text_Lambda([GetNote] { return FText::FromString(GetNote()); })
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				MakeValue(Tuning, Entry, Entry.Kind == EBFTuningKind::Numbers ? FMath::Max(ValueWidth, 210.f) : ValueWidth)
			];
	}
}
