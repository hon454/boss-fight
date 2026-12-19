#include "UI/BFResultBannerViewModel.h"

#include "UI/BFResultBannerRules.h"

namespace BFResultBannerViewModelData
{
	// Widget units of the screen height that the band height is a share of (the DPI curve scales a 1080 high screen by 1).
	constexpr float ScreenHeightUnits = 1080.f;
}

void UBFResultBannerViewModel::Play(const FBFResultBannerStyle& InStyle)
{
	Style = InStyle;
	Timing = InStyle.GetTiming();
	ElapsedSeconds = 0.f;
	bPlaying = true;
	UE_MVVM_SET_PROPERTY_VALUE(Text, Style.Text);
	UE_MVVM_SET_PROPERTY_VALUE(Font, Style.Font);
	UE_MVVM_SET_PROPERTY_VALUE(TextColor, FSlateColor(Style.TextColor));
	UE_MVVM_SET_PROPERTY_VALUE(BandColor, Style.BandColor);
	UE_MVVM_SET_PROPERTY_VALUE(BandHeight, Style.BandHeight * BFResultBannerViewModelData::ScreenHeightUnits);
	Apply();
}

void UBFResultBannerViewModel::Advance(float DeltaSeconds)
{
	if (!bPlaying)
	{
		return;
	}
	ElapsedSeconds += DeltaSeconds;
	Apply();
	if (BFResultBannerRules::IsFinished(Timing, ElapsedSeconds))
	{
		bPlaying = false;
	}
}

void UBFResultBannerViewModel::Stop()
{
	bPlaying = false;
	UE_MVVM_SET_PROPERTY_VALUE(Opacity, 0.f);
	UE_MVVM_SET_PROPERTY_VALUE(bVisible, false);
}

bool UBFResultBannerViewModel::IsFinished() const
{
	return !bPlaying && BFResultBannerRules::IsFinished(Timing, ElapsedSeconds);
}

void UBFResultBannerViewModel::Apply()
{
	const float NewOpacity = BFResultBannerRules::GetOpacity(Timing, ElapsedSeconds);
	const float Scale = BFResultBannerRules::GetTextScale(Timing, Style.TextStartScale, Style.TextEndScale, ElapsedSeconds);
	UE_MVVM_SET_PROPERTY_VALUE(Opacity, NewOpacity);
	UE_MVVM_SET_PROPERTY_VALUE(TextScale, FVector2D(Scale));
	UE_MVVM_SET_PROPERTY_VALUE(bVisible, NewOpacity > 0.f);
}
