#include "UI/BFTextButton.h"

#include "CommonTextBlock.h"

UBFTextButton::UBFTextButton(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bSelectable = true;
	bShouldSelectUponReceivingFocus = true;
	bInteractableWhenSelected = true;
	bToggleable = false;
}

void UBFTextButton::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	OnFocusLost().AddUObject(this, &ThisClass::ClearSelection);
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
