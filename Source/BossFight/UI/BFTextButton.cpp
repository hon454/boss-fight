#include "UI/BFTextButton.h"

#include "CommonTextBlock.h"

UBFTextButton::UBFTextButton(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bSelectable = true;
	bShouldSelectUponReceivingFocus = true;
	bInteractableWhenSelected = true;
	bToggleable = false;
	// Selects before the click is handled: a click that moves the focus away (a menu pushed over this one) then leaves it unselected.
	bTriggerClickedAfterSelection = true;
}

void UBFTextButton::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	OnFocusLost().AddUObject(this, &ThisClass::ClearSelection);
}

void UBFTextButton::NativeOnCurrentTextStyleChanged()
{
	Super::NativeOnCurrentTextStyleChanged();
	if (const TSubclassOf<UCommonTextStyle> TextStyle = GetCurrentTextStyleClass(); Label && TextStyle)
	{
		Label->SetStyle(TextStyle);
	}
}

void UBFTextButton::SetLabel(const FText& InLabel)
{
	if (Label)
	{
		Label->SetText(InLabel);
	}
}

FText UBFTextButton::GetLabel() const
{
	return Label ? Label->GetText() : FText::GetEmpty();
}
