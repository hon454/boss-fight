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

void UBFResultMenuWidget::NativeDestruct()
{
	if (ViewModel)
	{
		ViewModel->OnChoiceOpened.RemoveAll(this);
	}
	Super::NativeDestruct();
}

void UBFResultMenuWidget::SetViewModel(UBFResultMenuViewModel* InViewModel)
{
	if (ViewModel)
	{
		ViewModel->OnChoiceOpened.RemoveAll(this);
	}
	ViewModel = InViewModel;
	if (ViewModel)
	{
		ViewModel->OnChoiceOpened.AddUObject(this, &ThisClass::HandleChoiceOpened);
	}
	ApplyChoiceState();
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
	return ViewModel && ViewModel->CanChoose() ? RetryButton.Get() : nullptr;
}

// Until the band has fully faded in, the band takes no pointer and the buttons take no focus, so neither a click nor a navigation reaches
// a button that is not fully on screen (Q-021 review).
void UBFResultMenuWidget::ApplyChoiceState()
{
	const bool bCanChoose = ViewModel && ViewModel->CanChoose();
	if (PromptBand)
	{
		PromptBand->SetVisibility(bCanChoose ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::HitTestInvisible);
	}
	for (UBFTextButton* Button : { RetryButton.Get(), TitleButton.Get() })
	{
		if (Button)
		{
			Button->SetIsFocusable(bCanChoose);
		}
	}
}

void UBFResultMenuWidget::HandleChoiceOpened()
{
	ApplyChoiceState();
	RequestRefreshFocus();
	UE_LOG(LogBossFight, Log, TEXT("BFResultMenu choice opened band=%s"), PromptBand ? *UEnum::GetValueAsString(PromptBand->GetVisibility()) : TEXT("none"));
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
