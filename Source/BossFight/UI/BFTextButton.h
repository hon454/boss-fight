#pragma once

#include "CommonButtonBase.h"
#include "BFTextButton.generated.h"

class UCommonTextBlock;

// A CommonUI button with one text label. The label comes from a ViewModel binding to SetLabel.
// The button with the keyboard or gamepad focus is the selected one and draws the style's selected brushes. CommonUI draws the hovered
// brushes only under the mouse, so without this a menu driven by keys shows no highlight.
// The label takes the style's current text style when the style has one, as Lyra's buttons do: a style with a brighter selected or
// hovered text style brightens the focused label. A style without text styles leaves the label as the widget set it.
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
