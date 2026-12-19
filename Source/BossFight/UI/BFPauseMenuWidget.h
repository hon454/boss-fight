#pragma once

#include "UI/BFPauseScreenWidget.h"
#include "BFPauseMenuWidget.generated.h"

class UBFTextButton;

// The pause menu: continue, restart, the controls guide and back to the title. It starts on the continue button.
UCLASS(Abstract)
class BOSSFIGHT_API UBFPauseMenuWidget : public UBFPauseScreenWidget
{
	GENERATED_BODY()

public:
	UBFTextButton* GetContinueButton() const { return ContinueButton; }
	UBFTextButton* GetRestartButton() const { return RestartButton; }
	UBFTextButton* GetControlsButton() const { return ControlsButton; }
	UBFTextButton* GetTitleButton() const { return TitleButton; }

protected:
	virtual void NativeOnInitialized() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;
	virtual void HandleBackPressed() override;

private:
	void HandleContinueClicked();
	void HandleRestartClicked();
	void HandleControlsClicked();
	void HandleTitleClicked();

	UPROPERTY(BlueprintReadOnly, Category = "Pause Menu", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UBFTextButton> ContinueButton;

	UPROPERTY(BlueprintReadOnly, Category = "Pause Menu", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UBFTextButton> RestartButton;

	UPROPERTY(BlueprintReadOnly, Category = "Pause Menu", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UBFTextButton> ControlsButton;

	UPROPERTY(BlueprintReadOnly, Category = "Pause Menu", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UBFTextButton> TitleButton;
};
