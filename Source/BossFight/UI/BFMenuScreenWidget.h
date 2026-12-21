#pragma once

#include "CommonActivatableWidget.h"
#include "Containers/Ticker.h"
#include "BFMenuScreenWidget.generated.h"

class UBFMenuSoundSettings;
class UBFTextButton;
enum class EBFMenuSound : uint8;
enum class ECommonInputType : uint8;
struct FFocusEvent;
struct FUIInputConfig;

class UBFMenuScreenWidget;
DECLARE_MULTICAST_DELEGATE_TwoParams(FBFOnMenuSound, const UBFMenuScreenWidget&, EBFMenuSound);

// A menu with exactly one selected button: the one with the keyboard and gamepad focus (Q-022). The title screen, the pause menu, the
// controls guide and the result menu derive from it.
// - Moving the mouse onto a button selects it, so the arrows go on from there. A cursor that rests, or that the engine moves, selects nothing.
// - A press beside the buttons, and a right or middle press on one, leaves the selection as it is. Slate would give the focus to the game
//   viewport or to the pressed button.
// - A focus that falls back to the viewport or to nothing comes back to the last selected button.
// The last selection is forgotten when the menu is activated: a menu always opens on its first button, also when the controls guide closes
// over it. That is why it does not use CommonUI's bAutoRestoreFocus, which would come back to the button that opened the guide.
//
// Menu sounds (Q-023): a selection that moves to another button, however it moves, and a chosen button. The sound slots of CommonUI's
// button style do not fit: the hover slot answers only the mouse, and a map change cuts every sound that Slate plays.
UCLASS(Abstract)
class BOSSFIGHT_API UBFMenuScreenWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	void PlayMenuSound(EBFMenuSound Which) const;

	// For the tests: a menu plays a sound. It does not need an audio device.
	static FBFOnMenuSound OnMenuSound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu")
	TObjectPtr<const UBFMenuSoundSettings> MenuSounds;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual void NativeDestruct() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	// The button the menu opens on.
	virtual UBFTextButton* GetFirstButton() const PURE_VIRTUAL(UBFMenuScreenWidget::GetFirstButton, return nullptr;);
	// The button that leads back, which sounds as a cancel. Null for a menu without one.
	virtual UBFTextButton* GetCancelButton() const { return nullptr; }

private:
	// The last selected button, else the first one. Null while the menu's buttons take no focus.
	UBFTextButton* FindButtonToSelect() const;
	bool HasButtonFocus(const UBFTextButton& Button) const;
	// The player's focus is on no button, but on nothing or on a widget the menu lies in.
	bool HasLostFocus() const;

	void HandleButtonFocused(TWeakObjectPtr<UBFTextButton> Button);
	void HandleButtonReleased(TWeakObjectPtr<UBFTextButton> Button);
	void HandleButtonClicked(TWeakObjectPtr<UBFTextButton> Button);
	void HandleFocusChanging(const FFocusEvent& FocusEvent, const FWeakWidgetPath& OldPath, const TSharedPtr<SWidget>& OldWidget, const FWidgetPath& NewPath,
		const TSharedPtr<SWidget>& NewWidget);
	void HandleInputMethodChanged(ECommonInputType InputType);
	void HandleInputConfigChanged(const FUIInputConfig InputConfig);
	bool RestoreFocus(float DeltaSeconds);
	void StopWatching();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBFTextButton>> Buttons;

	TWeakObjectPtr<UBFTextButton> LastSelectedButton;
	// A mouse press moved the selection to the pressed button, so the move sound waits for the release: a click sounds as the choice alone.
	bool bMoveSoundWaits = false;
	TOptional<FVector2D> CursorPosition;
	FTSTicker::FDelegateHandle RestoreHandle;
};
