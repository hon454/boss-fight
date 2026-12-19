#pragma once

#include "MVVMViewModelBase.h"
#include "BFResultMenuViewModel.generated.h"

DECLARE_MULTICAST_DELEGATE(FBFOnResultMenuChoice);

UCLASS(BlueprintType)
class BOSSFIGHT_API UBFResultMenuViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void SetRetryLabel(const FText& InLabel);
	const FText& GetRetryLabel() const { return RetryLabel; }

	void SetTitleLabel(const FText& InLabel);
	const FText& GetTitleLabel() const { return TitleLabel; }

	void RequestRetry();
	FBFOnResultMenuChoice OnRetryRequested;

	void RequestTitle();
	FBFOnResultMenuChoice OnTitleRequested;

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Result Menu", meta = (AllowPrivateAccess = true))
	FText RetryLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Result Menu", meta = (AllowPrivateAccess = true))
	FText TitleLabel;
};
