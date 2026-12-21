#pragma once

#include "UI/BFMenuScreenWidget.h"
#include "BFResultMenuWidget.generated.h"

class UBFResultMenuViewModel;
class UBFTextButton;
class UImage;
class UTextBlock;

// The result menu after a victory or a death (spec Q-025): the screen darkens to black, then a band low on the screen asks to retry or
// go back to the title (spec Q-021). It takes the menu input while it is open. Until the band has fully faded in, the band takes no
// pointer and no button has the focus; then the retry button takes the focus.
UCLASS(Abstract)
class BOSSFIGHT_API UBFResultMenuWidget : public UBFMenuScreenWidget
{
	GENERATED_BODY()

public:
	void SetViewModel(UBFResultMenuViewModel* InViewModel);
	UBFTextButton* GetRetryButton() const { return RetryButton; }
	UBFTextButton* GetTitleButton() const { return TitleButton; }
	UImage* GetBlackoutImage() const { return BlackoutImage; }
	UWidget* GetPromptBand() const { return PromptBand; }
	UTextBlock* GetPromptTextBlock() const { return PromptTextBlock; }

	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual UBFTextButton* GetFirstButton() const override;

private:
	void ApplyChoiceState();
	void StopListening();
	void HandlePromptStarted();
	void HandleChoiceOpened();
	void HandleRetryClicked();
	void HandleTitleClicked();

	UPROPERTY(BlueprintReadOnly, Category = "Result Menu", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UImage> BlackoutImage;

	UPROPERTY(BlueprintReadOnly, Category = "Result Menu", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UWidget> PromptBand;

	UPROPERTY(BlueprintReadOnly, Category = "Result Menu", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UTextBlock> PromptTextBlock;

	UPROPERTY(BlueprintReadOnly, Category = "Result Menu", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UBFTextButton> RetryButton;

	UPROPERTY(BlueprintReadOnly, Category = "Result Menu", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UBFTextButton> TitleButton;

	UPROPERTY(Transient)
	TObjectPtr<UBFResultMenuViewModel> ViewModel;
};
