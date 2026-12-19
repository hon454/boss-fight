#include "UI/BFTitleScreenWidget.h"

#include "BossFight.h"
#include "Input/UIActionBindingHandle.h"
#include "MVVMSubsystem.h"
#include "UI/BFTextButton.h"
#include "UI/BFTitleScreenViewModel.h"
#include "View/MVVMView.h"

void UBFTitleScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (StartButton)
	{
		StartButton->OnClicked().AddUObject(this, &ThisClass::HandleStartClicked);
	}
	if (QuitButton)
	{
		QuitButton->OnClicked().AddUObject(this, &ThisClass::HandleQuitClicked);
	}
}

void UBFTitleScreenWidget::SetViewModel(UBFTitleScreenViewModel* InViewModel)
{
	ViewModel = InViewModel;
	UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(this);
	const bool bSet = View && InViewModel && View->SetViewModelByClass(InViewModel);
	UE_LOG(LogBossFight, Log, TEXT("BFTitleScreen view model=%s set=%d"), *GetNameSafe(InViewModel), bSet ? 1 : 0);
}

TOptional<FUIInputConfig> UBFTitleScreenWidget::GetDesiredInputConfig() const
{
	return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture, false);
}

UWidget* UBFTitleScreenWidget::NativeGetDesiredFocusTarget() const
{
	return StartButton;
}

void UBFTitleScreenWidget::HandleStartClicked()
{
	UE_LOG(LogBossFight, Log, TEXT("BFTitleScreen start chosen view_model=%s"), *GetNameSafe(ViewModel));
	if (ViewModel)
	{
		ViewModel->RequestStart();
	}
}

void UBFTitleScreenWidget::HandleQuitClicked()
{
	UE_LOG(LogBossFight, Log, TEXT("BFTitleScreen quit chosen view_model=%s"), *GetNameSafe(ViewModel));
	if (ViewModel)
	{
		ViewModel->RequestQuit();
	}
}
