#pragma once

#include "CommonActivatableWidget.h"
#include "BFTitleScreenWidget.generated.h"

class UBFTextButton;
class UBFTitleScreenViewModel;

// The title screen: the logo picture and a start and a quit button on plain black. Only the button labels are bound. It takes the menu input
// and starts on the start button.
UCLASS(Abstract)
class BOSSFIGHT_API UBFTitleScreenWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	void SetViewModel(UBFTitleScreenViewModel* InViewModel);
	UBFTitleScreenViewModel* GetViewModel() const { return ViewModel; }
	UBFTextButton* GetStartButton() const { return StartButton; }
	UBFTextButton* GetQuitButton() const { return QuitButton; }

	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

protected:
	virtual void NativeOnInitialized() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

private:
	void HandleStartClicked();
	void HandleQuitClicked();

	UPROPERTY(BlueprintReadOnly, Category = "Title Screen", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UBFTextButton> StartButton;

	UPROPERTY(BlueprintReadOnly, Category = "Title Screen", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UBFTextButton> QuitButton;

	UPROPERTY(Transient)
	TObjectPtr<UBFTitleScreenViewModel> ViewModel;
};
