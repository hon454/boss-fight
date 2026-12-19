#include "UI/BFPauseMenuViewModel.h"

#include "UI/BFPauseMenuSettings.h"

void UBFPauseMenuViewModel::SetTexts(const UBFPauseMenuSettings* Settings)
{
	if (!Settings)
	{
		return;
	}
	UE_MVVM_SET_PROPERTY_VALUE(MenuTitle, Settings->MenuTitle);
	UE_MVVM_SET_PROPERTY_VALUE(ContinueLabel, Settings->ContinueLabel);
	UE_MVVM_SET_PROPERTY_VALUE(RestartLabel, Settings->RestartLabel);
	UE_MVVM_SET_PROPERTY_VALUE(ControlsLabel, Settings->ControlsLabel);
	UE_MVVM_SET_PROPERTY_VALUE(TitleLabel, Settings->TitleLabel);
	UE_MVVM_SET_PROPERTY_VALUE(ControlsTitle, Settings->ControlsTitle);
	UE_MVVM_SET_PROPERTY_VALUE(ActionHeader, Settings->ActionHeader);
	UE_MVVM_SET_PROPERTY_VALUE(KeyboardHeader, Settings->KeyboardHeader);
	UE_MVVM_SET_PROPERTY_VALUE(GamepadHeader, Settings->GamepadHeader);
	UE_MVVM_SET_PROPERTY_VALUE(BackLabel, Settings->BackLabel);
}

void UBFPauseMenuViewModel::SetRows(TArray<FBFControlsGuideRowView> InRows)
{
	Rows = MoveTemp(InRows);
}

void UBFPauseMenuViewModel::RequestContinue()
{
	OnContinueRequested.Broadcast();
}

void UBFPauseMenuViewModel::RequestRestart()
{
	OnRestartRequested.Broadcast();
}

void UBFPauseMenuViewModel::RequestControls()
{
	OnControlsRequested.Broadcast();
}

void UBFPauseMenuViewModel::RequestTitle()
{
	OnTitleRequested.Broadcast();
}

void UBFPauseMenuViewModel::RequestControlsBack()
{
	OnControlsBackRequested.Broadcast();
}
