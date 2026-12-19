#include "UI/BFResultMenuViewModel.h"

void UBFResultMenuViewModel::SetRetryLabel(const FText& InLabel)
{
	UE_MVVM_SET_PROPERTY_VALUE(RetryLabel, InLabel);
}

void UBFResultMenuViewModel::RequestRetry()
{
	OnRetryRequested.Broadcast();
}

void UBFResultMenuViewModel::SetTitleLabel(const FText& InLabel)
{
	UE_MVVM_SET_PROPERTY_VALUE(TitleLabel, InLabel);
}

void UBFResultMenuViewModel::RequestTitle()
{
	OnTitleRequested.Broadcast();
}
