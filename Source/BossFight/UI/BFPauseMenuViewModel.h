#pragma once

#include "MVVMViewModelBase.h"
#include "UI/BFControlsGuideRules.h"
#include "BFPauseMenuViewModel.generated.h"

class UBFPauseMenuSettings;

DECLARE_MULTICAST_DELEGATE(FBFOnPauseMenuChoice);

// The pause menu and its controls guide. The guide's rows are set each time the guide opens, so they follow the current mapping.
UCLASS(BlueprintType)
class BOSSFIGHT_API UBFPauseMenuViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void SetTexts(const UBFPauseMenuSettings* Settings);

	const FText& GetMenuTitle() const { return MenuTitle; }
	const FText& GetContinueLabel() const { return ContinueLabel; }
	const FText& GetRestartLabel() const { return RestartLabel; }
	const FText& GetControlsLabel() const { return ControlsLabel; }
	const FText& GetTitleLabel() const { return TitleLabel; }
	const FText& GetControlsTitle() const { return ControlsTitle; }
	const FText& GetBackLabel() const { return BackLabel; }

	void SetRows(TArray<FBFControlsGuideRowView> InRows);
	const TArray<FBFControlsGuideRowView>& GetRows() const { return Rows; }

	void RequestContinue();
	FBFOnPauseMenuChoice OnContinueRequested;

	void RequestRestart();
	FBFOnPauseMenuChoice OnRestartRequested;

	void RequestControls();
	FBFOnPauseMenuChoice OnControlsRequested;

	void RequestTitle();
	FBFOnPauseMenuChoice OnTitleRequested;

	void RequestControlsBack();
	FBFOnPauseMenuChoice OnControlsBackRequested;

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Pause Menu", meta = (AllowPrivateAccess = true))
	FText MenuTitle;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Pause Menu", meta = (AllowPrivateAccess = true))
	FText ContinueLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Pause Menu", meta = (AllowPrivateAccess = true))
	FText RestartLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Pause Menu", meta = (AllowPrivateAccess = true))
	FText ControlsLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Pause Menu", meta = (AllowPrivateAccess = true))
	FText TitleLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Controls Guide", meta = (AllowPrivateAccess = true))
	FText ControlsTitle;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Controls Guide", meta = (AllowPrivateAccess = true))
	FText ActionHeader;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Controls Guide", meta = (AllowPrivateAccess = true))
	FText KeyboardHeader;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Controls Guide", meta = (AllowPrivateAccess = true))
	FText GamepadHeader;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Controls Guide", meta = (AllowPrivateAccess = true))
	FText BackLabel;

	UPROPERTY(Transient)
	TArray<FBFControlsGuideRowView> Rows;
};
