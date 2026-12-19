#include "UI/BFResultMenuWidget.h"

#include "BossFight.h"
#include "Input/UIActionBindingHandle.h"
#include "MVVMSubsystem.h"
#include "UI/BFResultMenuViewModel.h"
#include "UI/BFTextButton.h"
#include "View/MVVMView.h"

void UBFResultMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (RetryButton)
	{
		RetryButton->OnClicked().AddUObject(this, &ThisClass::HandleRetryClicked);
	}
	if (TitleButton)
	{
		TitleButton->OnClicked().AddUObject(this, &ThisClass::HandleTitleClicked);
	}
}

void UBFResultMenuWidget::SetViewModel(UBFResultMenuViewModel* InViewModel)
{
	ViewModel = InViewModel;
	UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(this);
	const bool bSet = View && InViewModel && View->SetViewModelByClass(InViewModel);
	UE_LOG(LogBossFight, Log, TEXT("BFResultMenu view model=%s set=%d"), *GetNameSafe(InViewModel), bSet ? 1 : 0);
}

TOptional<FUIInputConfig> UBFResultMenuWidget::GetDesiredInputConfig() const
{
	FUIInputConfig Config(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture, false);
	Config.bIgnoreMoveInput = true;
	Config.bIgnoreLookInput = true;
	return Config;
}

UWidget* UBFResultMenuWidget::NativeGetDesiredFocusTarget() const
{
	return RetryButton;
}

void UBFResultMenuWidget::HandleRetryClicked()
{
	UE_LOG(LogBossFight, Log, TEXT("BFResultMenu retry chosen view_model=%s"), *GetNameSafe(ViewModel));
	if (ViewModel)
	{
		ViewModel->RequestRetry();
	}
}

void UBFResultMenuWidget::HandleTitleClicked()
{
	UE_LOG(LogBossFight, Log, TEXT("BFResultMenu title chosen view_model=%s"), *GetNameSafe(ViewModel));
	if (ViewModel)
	{
		ViewModel->RequestTitle();
	}
}
