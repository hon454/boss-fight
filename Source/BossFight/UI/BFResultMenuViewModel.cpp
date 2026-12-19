#include "UI/BFResultMenuViewModel.h"

void UBFResultMenuViewModel::SetRetryLabel(const FText& InLabel)
{
	UE_MVVM_SET_PROPERTY_VALUE(RetryLabel, InLabel);
}

void UBFResultMenuViewModel::RequestRetry()
{
	OnRetryRequested.Broadcast();
}
