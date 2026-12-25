#include "UI/BFOpeningCoverWidget.h"

#include "Blueprint/WidgetTree.h"
#include "BossFight.h"
#include "Components/Image.h"

namespace BFOpeningCoverData
{
	constexpr float MaxStepSeconds = 1.f / 30.f;
}

void UBFOpeningCoverWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UImage* Black = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Black"));
	Black->SetColorAndOpacity(FLinearColor::Black);
	WidgetTree->RootWidget = Black;
	Apply();
}

void UBFOpeningCoverWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Advance(InDeltaTime);
}

void UBFOpeningCoverWidget::Cover(const FBFResultBannerTiming& InTiming)
{
	Timing = InTiming;
	ElapsedSeconds = 0.f;
	Apply();
	UE_LOG(LogBossFight, Log, TEXT("BFOpening covers hold=%.3f fade=%.3f frame=%llu"), Timing.HoldSeconds, Timing.FadeOutSeconds, GFrameCounter);
}

void UBFOpeningCoverWidget::Advance(float DeltaSeconds)
{
	if (bHeld || BFResultBannerRules::IsFinished(Timing, ElapsedSeconds))
	{
		return;
	}
	ElapsedSeconds += FMath::Min(DeltaSeconds, BFOpeningCoverData::MaxStepSeconds);
	Apply();
	if (BFResultBannerRules::IsFinished(Timing, ElapsedSeconds))
	{
		UE_LOG(LogBossFight, Log, TEXT("BFOpening clear frame=%llu"), GFrameCounter);
	}
}

void UBFOpeningCoverWidget::Apply()
{
	SetRenderOpacity(GetDarkness());
	SetVisibility(BFResultBannerRules::IsFinished(Timing, ElapsedSeconds) ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}
