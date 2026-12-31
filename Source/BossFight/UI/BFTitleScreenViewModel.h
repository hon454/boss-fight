#pragma once

#include "MVVMViewModelBase.h"
#include "BFTitleScreenViewModel.generated.h"

class UBFTitleSettings;

DECLARE_MULTICAST_DELEGATE(FBFOnTitleScreenChoice);

UCLASS(BlueprintType)
class BOSSFIGHT_API UBFTitleScreenViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void SetTexts(const UBFTitleSettings* Settings);
	void SetStartLabel(const FText& Label);
	const FText& GetGameName() const { return GameName; }
	const FText& GetStartLabel() const { return StartLabel; }
	const FText& GetQuitLabel() const { return QuitLabel; }

	void RequestStart();
	FBFOnTitleScreenChoice OnStartRequested;

	void RequestQuit();
	FBFOnTitleScreenChoice OnQuitRequested;

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Title Screen", meta = (AllowPrivateAccess = true))
	FText GameName;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Title Screen", meta = (AllowPrivateAccess = true))
	FText StartLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Title Screen", meta = (AllowPrivateAccess = true))
	FText QuitLabel;
};
