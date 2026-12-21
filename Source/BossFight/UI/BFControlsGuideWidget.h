#pragma once

#include "UI/BFPauseScreenWidget.h"
#include "BFControlsGuideWidget.generated.h"

class UBFControlsGuideRowWidget;
class UBFTextButton;
class UPanelWidget;

// The controls guide over the pause menu: one row per action of the player's mapping. The rows are made again each time it opens.
UCLASS(Abstract)
class BOSSFIGHT_API UBFControlsGuideWidget : public UBFPauseScreenWidget
{
	GENERATED_BODY()

public:
	UBFTextButton* GetBackButton() const { return BackButton; }
	int32 GetRowCount() const;
	UBFControlsGuideRowWidget* GetRow(int32 Index) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Controls Guide")
	TSubclassOf<UBFControlsGuideRowWidget> RowClass;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnActivated() override;
	virtual UBFTextButton* GetFirstButton() const override;
	virtual UBFTextButton* GetCancelButton() const override;
	virtual void HandleBackPressed() override;

private:
	void RebuildRows();
	void HandleBackClicked();

	UPROPERTY(BlueprintReadOnly, Category = "Controls Guide", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UBFTextButton> BackButton;

	UPROPERTY(BlueprintReadOnly, Category = "Controls Guide", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UPanelWidget> RowsBox;
};
