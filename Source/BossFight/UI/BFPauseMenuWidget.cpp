#include "UI/BFPauseMenuWidget.h"

#include "BossFight.h"
#include "UI/BFPauseMenuViewModel.h"
#include "UI/BFTextButton.h"

void UBFPauseMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (ContinueButton)
	{
		ContinueButton->OnClicked().AddUObject(this, &ThisClass::HandleContinueClicked);
	}
	if (RestartButton)
	{
		RestartButton->OnClicked().AddUObject(this, &ThisClass::HandleRestartClicked);
	}
	if (ControlsButton)
	{
		ControlsButton->OnClicked().AddUObject(this, &ThisClass::HandleControlsClicked);
	}
	if (TitleButton)
	{
		TitleButton->OnClicked().AddUObject(this, &ThisClass::HandleTitleClicked);
	}
}

UBFTextButton* UBFPauseMenuWidget::GetFirstButton() const
{
	return ContinueButton;
}

void UBFPauseMenuWidget::HandleBackPressed()
{
	HandleContinueClicked();
}

void UBFPauseMenuWidget::HandleContinueClicked()
{
	UE_LOG(LogBossFight, Log, TEXT("BFPauseMenu continue chosen view_model=%s"), *GetNameSafe(GetViewModel()));
	if (UBFPauseMenuViewModel* ViewModel = GetViewModel())
	{
		ViewModel->RequestContinue();
	}
}

void UBFPauseMenuWidget::HandleRestartClicked()
{
	UE_LOG(LogBossFight, Log, TEXT("BFPauseMenu restart chosen view_model=%s"), *GetNameSafe(GetViewModel()));
	if (UBFPauseMenuViewModel* ViewModel = GetViewModel())
	{
		ViewModel->RequestRestart();
	}
}

void UBFPauseMenuWidget::HandleControlsClicked()
{
	UE_LOG(LogBossFight, Log, TEXT("BFPauseMenu controls chosen view_model=%s"), *GetNameSafe(GetViewModel()));
	if (UBFPauseMenuViewModel* ViewModel = GetViewModel())
	{
		ViewModel->RequestControls();
	}
}

void UBFPauseMenuWidget::HandleTitleClicked()
{
	UE_LOG(LogBossFight, Log, TEXT("BFPauseMenu title chosen view_model=%s"), *GetNameSafe(GetViewModel()));
	if (UBFPauseMenuViewModel* ViewModel = GetViewModel())
	{
		// The menu stands until the map opens, and the releases still reach it.
		DisarmActions();
		ViewModel->RequestTitle();
	}
}
