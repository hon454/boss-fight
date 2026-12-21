#pragma once

#include "Input/UIActionBindingHandle.h"
#include "UI/BFMenuScreenWidget.h"
#include "BFPauseScreenWidget.generated.h"

class UBFPauseMenuViewModel;

// A screen of the paused game: the pause menu or the controls guide. It takes the menu input while it is open. Two CommonUI actions of its
// own act on it (ADR 0011): UI.Action.Pause, the pause keys, resumes the game, and UI.Action.Back, the gamepad's B, steps back one screen.
// CommonUI routes them through the game viewport, so they work wherever the focus is, also while it is off the menu. Each acts when
// its key comes back up, and only after the screen saw the key go down: a key that acted on its press would still be down once the game had
// the input again, and its repeats would reach the game as a new press (a held Menu button opened the menu again, 2026-12-19 smoke run).
// The release of the press that opened the menu therefore does nothing.
UCLASS(Abstract)
class BOSSFIGHT_API UBFPauseScreenWidget : public UBFMenuScreenWidget
{
	GENERATED_BODY()

public:
	void SetViewModel(UBFPauseMenuViewModel* InViewModel);
	UBFPauseMenuViewModel* GetViewModel() const { return PauseViewModel; }

	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

	// For the tests: the screen registered both actions with a key press and a key release binding each.
	bool HasActionBindings() const;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnDeactivated() override;
	// A key already held down does nothing when it comes back up.
	void DisarmActions();
	virtual void HandleBackPressed() PURE_VIRTUAL(UBFPauseScreenWidget::HandleBackPressed, );

private:
	void HandlePausePressed();
	void HandlePauseReleased();
	void HandleBackActionPressed();
	void HandleBackActionReleased();

	UPROPERTY(Transient)
	TObjectPtr<UBFPauseMenuViewModel> PauseViewModel;

	TArray<FUIActionBindingHandle> ScreenActionHandles;

	// The screen saw the action's key go down while it was active.
	bool bPauseArmed = false;
	bool bBackArmed = false;
};
