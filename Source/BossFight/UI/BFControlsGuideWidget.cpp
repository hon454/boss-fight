#include "UI/BFControlsGuideWidget.h"

#include "BossFight.h"
#include "Components/PanelWidget.h"
#include "UI/BFControlsGuideRowWidget.h"
#include "UI/BFPauseMenuViewModel.h"
#include "UI/BFTextButton.h"

void UBFControlsGuideWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (BackButton)
	{
		BackButton->OnClicked().AddUObject(this, &ThisClass::HandleBackClicked);
	}
}

void UBFControlsGuideWidget::NativeOnActivated()
{
	RebuildRows();
	Super::NativeOnActivated();
}

UBFTextButton* UBFControlsGuideWidget::GetFirstButton() const
{
	return BackButton;
}

UBFTextButton* UBFControlsGuideWidget::GetCancelButton() const
{
	return BackButton;
}

int32 UBFControlsGuideWidget::GetRowCount() const
{
	return RowsBox ? RowsBox->GetChildrenCount() : 0;
}

UBFControlsGuideRowWidget* UBFControlsGuideWidget::GetRow(int32 Index) const
{
	return RowsBox ? Cast<UBFControlsGuideRowWidget>(RowsBox->GetChildAt(Index)) : nullptr;
}

void UBFControlsGuideWidget::RebuildRows()
{
	if (!RowsBox)
	{
		return;
	}
	RowsBox->ClearChildren();
	const UBFPauseMenuViewModel* ViewModel = GetViewModel();
	if (!ViewModel || !RowClass)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFControlsGuide has no rows to show view_model=%s row_class=%s"), *GetNameSafe(ViewModel), *GetNameSafe(RowClass.Get()));
		return;
	}
	for (const FBFControlsGuideRowView& Row : ViewModel->GetRows())
	{
		if (UBFControlsGuideRowWidget* RowWidget = CreateWidget<UBFControlsGuideRowWidget>(this, RowClass))
		{
			RowWidget->SetRow(Row);
			RowsBox->AddChild(RowWidget);
		}
	}
	UE_LOG(LogBossFight, Log, TEXT("BFControlsGuide rows=%d"), RowsBox->GetChildrenCount());
}

void UBFControlsGuideWidget::HandleBackPressed()
{
	HandleBackClicked();
}

void UBFControlsGuideWidget::HandleBackClicked()
{
	UE_LOG(LogBossFight, Log, TEXT("BFControlsGuide back chosen view_model=%s"), *GetNameSafe(GetViewModel()));
	if (UBFPauseMenuViewModel* ViewModel = GetViewModel())
	{
		ViewModel->RequestControlsBack();
	}
}
