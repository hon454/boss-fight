#include "UI/BFTitleScreenViewModel.h"

#include "UI/BFTitleSettings.h"

void UBFTitleScreenViewModel::SetTexts(const UBFTitleSettings* Settings)
{
	UE_MVVM_SET_PROPERTY_VALUE(GameName, Settings ? Settings->GameName : FText::GetEmpty());
	UE_MVVM_SET_PROPERTY_VALUE(StartLabel, Settings ? Settings->StartLabel : FText::GetEmpty());
	UE_MVVM_SET_PROPERTY_VALUE(QuitLabel, Settings ? Settings->QuitLabel : FText::GetEmpty());
}

void UBFTitleScreenViewModel::SetStartLabel(const FText& Label)
{
	UE_MVVM_SET_PROPERTY_VALUE(StartLabel, Label);
}

void UBFTitleScreenViewModel::RequestStart()
{
	OnStartRequested.Broadcast();
}

void UBFTitleScreenViewModel::RequestQuit()
{
	OnQuitRequested.Broadcast();
}
