#include "UI/BFBlackCoverWidget.h"

#include "Blueprint/WidgetTree.h"
#include "BossFight.h"
#include "Components/Image.h"
#include "UI/BFBlackCoverRules.h"

namespace BFBlackCoverData
{
	constexpr float MaxStepSeconds = 1.f / 30.f;
}

void UBFBlackCoverWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UImage* Black = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Black"));
	Black->SetColorAndOpacity(FLinearColor::Black);
	WidgetTree->RootWidget = Black;
	Apply();
}

void UBFBlackCoverWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Advance(InDeltaTime);
}

void UBFBlackCoverWidget::Cover(const FBFResultBannerTiming& InTiming)
{
	ClosingFromDarkness.Reset();
	Timing = InTiming;
	ElapsedSeconds = 0.f;
	Apply();
	UE_LOG(LogBossFight, Log, TEXT("BFOpening covers hold=%.3f fade=%.3f frame=%llu"), Timing.HoldSeconds, Timing.FadeOutSeconds, GFrameCounter);
}

void UBFBlackCoverWidget::Advance(float DeltaSeconds)
{
	if (bHeld || ClosingFromDarkness || BFResultBannerRules::IsFinished(Timing, ElapsedSeconds))
	{
		return;
	}
	ElapsedSeconds += FMath::Min(DeltaSeconds, BFBlackCoverData::MaxStepSeconds);
	Apply();
	if (BFResultBannerRules::IsFinished(Timing, ElapsedSeconds))
	{
		UE_LOG(LogBossFight, Log, TEXT("BFOpening clear frame=%llu"), GFrameCounter);
	}
}

void UBFBlackCoverWidget::Close(float CloseSeconds)
{
	ClosingFromDarkness = GetDarkness();
	ClosingSeconds = CloseSeconds;
	UE_LOG(LogBossFight, Log, TEXT("BFCover closes from=%.3f seconds=%.3f frame=%llu"), *ClosingFromDarkness, ClosingSeconds, GFrameCounter);
	SetClosingElapsed(0.0);
}

void UBFBlackCoverWidget::SetClosingElapsed(double Seconds)
{
	ClosingElapsedSeconds = Seconds;
	Apply();
}

float UBFBlackCoverWidget::GetDarkness() const
{
	return ClosingFromDarkness ? BFBlackCoverRules::GetClosingDarkness(*ClosingFromDarkness, ClosingSeconds, ClosingElapsedSeconds)
		: BFResultBannerRules::GetOpacity(Timing, ElapsedSeconds);
}

void UBFBlackCoverWidget::Apply()
{
	SetRenderOpacity(GetDarkness());
	SetVisibility(!ClosingFromDarkness && BFResultBannerRules::IsFinished(Timing, ElapsedSeconds) ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}
