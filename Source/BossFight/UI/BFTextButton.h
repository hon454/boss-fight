#pragma once

#include "CommonButtonBase.h"
#include "BFTextButton.generated.h"

class UCommonTextBlock;

// A CommonUI button with one text label. The label comes from a ViewModel binding to SetLabel.
// The button with the keyboard or gamepad focus is the selected one and draws the style's selected brushes. Only that one is highlighted:
// the menu gives a button the focus when the mouse moves onto it (UBFMenuScreenWidget), and the styles draw a hovered button as they draw it
// without the mouse.
// The label takes the style's current text style when the style has one, as Lyra's buttons do: a style with a brighter selected text style
// brightens the selected label. A style without text styles leaves the label as the widget set it.
UCLASS(Abstract)
class BOSSFIGHT_API UBFTextButton : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	UBFTextButton(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	UFUNCTION(BlueprintCallable, Category = "Button")
	void SetLabel(const FText& InLabel);

	FText GetLabel() const;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnCurrentTextStyleChanged() override;

private:
	UPROPERTY(BlueprintReadOnly, Category = "Button", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UCommonTextBlock> Label;
};
