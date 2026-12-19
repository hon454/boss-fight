#include "UI/BFTextButton.h"

#include "CommonTextBlock.h"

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
