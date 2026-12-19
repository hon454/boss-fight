#pragma once

#include "CommonButtonBase.h"
#include "BFTextButton.generated.h"

class UCommonTextBlock;

// A CommonUI button with one text label. The label comes from a ViewModel binding to SetLabel.
UCLASS(Abstract)
class BOSSFIGHT_API UBFTextButton : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Button")
	void SetLabel(const FText& InLabel);

	FText GetLabel() const;

private:
	UPROPERTY(BlueprintReadOnly, Category = "Button", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UCommonTextBlock> Label;
};
