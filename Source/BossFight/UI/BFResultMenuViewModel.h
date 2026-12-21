#pragma once

#include "MVVMViewModelBase.h"
#include "UI/BFResultBannerRules.h"
#include "BFResultMenuViewModel.generated.h"

DECLARE_MULTICAST_DELEGATE(FBFOnResultMenuPrompt);
DECLARE_MULTICAST_DELEGATE(FBFOnResultMenuChoice);

UCLASS(BlueprintType)
class BOSSFIGHT_API UBFResultMenuViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void SetPromptText(const FText& InText);
	const FText& GetPromptText() const { return PromptText; }

	void SetRetryLabel(const FText& InLabel);
	const FText& GetRetryLabel() const { return RetryLabel; }

	void SetTitleLabel(const FText& InLabel);
	const FText& GetTitleLabel() const { return TitleLabel; }

	// Starts the blackout from clear and the prompt band from hidden (spec Q-021 AC1).
	void Open(const FBFResultMenuTiming& InTiming);
	void Advance(float DeltaSeconds);
	// Clears the blackout and hides the prompt band, so nothing of the menu stays on screen after it.
	void Close();

	bool IsOpen() const { return bOpen; }
	bool CanChoose() const;
	float GetElapsedSeconds() const { return ElapsedSeconds; }
	float GetBlackoutOpacity() const { return BlackoutOpacity; }
	float GetPromptOpacity() const { return PromptOpacity; }

	// Broadcast once per opening, on the advance that starts the prompt band's fade-in.
	FBFOnResultMenuPrompt OnPromptStarted;

	// Broadcast once per opening, on the advance that makes CanChoose true.
	FBFOnResultMenuChoice OnChoiceOpened;

	// A choice made before CanChoose is dropped: the band is not fully on screen yet.
	void RequestRetry();
	FBFOnResultMenuChoice OnRetryRequested;

	void RequestTitle();
	FBFOnResultMenuChoice OnTitleRequested;

private:
	void Apply();

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Result Menu", meta = (AllowPrivateAccess = true))
	FText PromptText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Result Menu", meta = (AllowPrivateAccess = true))
	FText RetryLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Result Menu", meta = (AllowPrivateAccess = true))
	FText TitleLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Result Menu", meta = (AllowPrivateAccess = true))
	float BlackoutOpacity = 0.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Result Menu", meta = (AllowPrivateAccess = true))
	float PromptOpacity = 0.f;

	FBFResultMenuTiming Timing;
	float ElapsedSeconds = 0.f;
	bool bOpen = false;
	bool bPromptStarted = false;
};
