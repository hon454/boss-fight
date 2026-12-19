#pragma once

#include "CommonActivatableWidget.h"
#include "BFResultMenuWidget.generated.h"

class UBFResultMenuViewModel;
class UBFTextButton;

// The result menu after a victory: retry or go back to the title. It takes the menu input while it is open and starts on the retry button.
UCLASS(Abstract)
class BOSSFIGHT_API UBFResultMenuWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	void SetViewModel(UBFResultMenuViewModel* InViewModel);
	UBFTextButton* GetRetryButton() const { return RetryButton; }
	UBFTextButton* GetTitleButton() const { return TitleButton; }

	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

protected:
	virtual void NativeOnInitialized() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

private:
	void HandleRetryClicked();
	void HandleTitleClicked();

	UPROPERTY(BlueprintReadOnly, Category = "Result Menu", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UBFTextButton> RetryButton;

	UPROPERTY(BlueprintReadOnly, Category = "Result Menu", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UBFTextButton> TitleButton;

	UPROPERTY(Transient)
	TObjectPtr<UBFResultMenuViewModel> ViewModel;
};
