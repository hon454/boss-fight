#include "UI/BFResultMenuViewModel.h"

#include "BossFight.h"

void UBFResultMenuViewModel::SetPromptText(const FText& InText)
{
	UE_MVVM_SET_PROPERTY_VALUE(PromptText, InText);
}

void UBFResultMenuViewModel::SetRetryLabel(const FText& InLabel)
{
	UE_MVVM_SET_PROPERTY_VALUE(RetryLabel, InLabel);
}

void UBFResultMenuViewModel::SetTitleLabel(const FText& InLabel)
{
	UE_MVVM_SET_PROPERTY_VALUE(TitleLabel, InLabel);
}

void UBFResultMenuViewModel::Open(const FBFResultMenuTiming& InTiming)
{
	Timing = InTiming;
	ElapsedSeconds = 0.f;
	bOpen = true;
	bPromptStarted = false;
	Apply();
}

void UBFResultMenuViewModel::Advance(float DeltaSeconds)
{
	if (!bOpen)
	{
		return;
	}
	const bool bCouldChoose = CanChoose();
	ElapsedSeconds += DeltaSeconds;
	Apply();
	if (!bPromptStarted && BFResultBannerRules::HasPromptStarted(Timing, ElapsedSeconds))
	{
		bPromptStarted = true;
		OnPromptStarted.Broadcast();
	}
	if (!bCouldChoose && CanChoose())
	{
		OnChoiceOpened.Broadcast();
	}
}

void UBFResultMenuViewModel::Close()
{
	bOpen = false;
	ElapsedSeconds = 0.f;
	UE_MVVM_SET_PROPERTY_VALUE(BlackoutOpacity, 0.f);
	UE_MVVM_SET_PROPERTY_VALUE(PromptOpacity, 0.f);
}

bool UBFResultMenuViewModel::CanChoose() const
{
	return bOpen && BFResultBannerRules::CanChoose(Timing, ElapsedSeconds);
}

void UBFResultMenuViewModel::RequestRetry()
{
	if (!CanChoose())
	{
		UE_LOG(LogBossFight, Log, TEXT("BFResultMenu retry dropped: the prompt band is not fully shown yet open=%d elapsed=%.3f"), bOpen ? 1 : 0, ElapsedSeconds);
		return;
	}
	OnRetryRequested.Broadcast();
}

void UBFResultMenuViewModel::RequestTitle()
{
	if (!CanChoose())
	{
		UE_LOG(LogBossFight, Log, TEXT("BFResultMenu title dropped: the prompt band is not fully shown yet open=%d elapsed=%.3f"), bOpen ? 1 : 0, ElapsedSeconds);
		return;
	}
	OnTitleRequested.Broadcast();
}

void UBFResultMenuViewModel::Apply()
{
	UE_MVVM_SET_PROPERTY_VALUE(BlackoutOpacity, BFResultBannerRules::GetBlackoutOpacity(Timing, ElapsedSeconds));
	UE_MVVM_SET_PROPERTY_VALUE(PromptOpacity, BFResultBannerRules::GetPromptOpacity(Timing, ElapsedSeconds));
}
