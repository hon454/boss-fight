#pragma once

#include "GameFramework/PlayerController.h"
#include "BFPlayerController.generated.h"

class FBFCursorHolder;
class FBFCursorMoveFilter;
class FBFHeldKeyInputProcessor;
class UInputAction;

enum class EBFInputHoldReason : uint8
{
	Intro,
	Tuning
};

UCLASS()
class BOSSFIGHT_API ABFPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ABFPlayerController();

	// The buttons held now do nothing until they are let go and pressed again, as after the retry from a death (Q-012). The pause menu's
	// restart calls it while the world still stands, and the result menu's restart calls it before the retry (Q-025). Only keys of
	// Boolean actions are kept (BFHeldKeyRules). Flushing the pressed keys takes the held keys off the player input, so nothing starts
	// anew when the world runs again. The stick goes on moving. A keyboard move key moves again once it repeats or is pressed again.
	// A held button of LiveAction, if any, goes on working: the retry after a death does not stop the walk.
	void KeepHeldButtonsInert(const UInputAction* LiveAction = nullptr);

	// Held, the pawn hears no input and lets go of the buttons it had: what it does now runs out, and it stands still. The HUD still hears
	// its own keys. Released, the buttons held through it stay inert and the stick goes on, as after a retry. The pawn hears its input
	// again when no reason is left, in whatever order they come and go.
	void SetPawnInputHeld(EBFInputHoldReason Reason, bool bHeld);

	// For the tests: the key is kept inert.
	bool IsKeyKeptInert(const FKey& Key) const;

	virtual void PlayerTick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

protected:
	virtual void BeginPlay() override;

private:
	// Logs what moves the pawn when it changes: the move keys or the stick, and every key that is down for the raw key events. A move key
	// in the first list and not in the second one is stuck.
	void LogMoveSources();

	TSharedPtr<FBFHeldKeyInputProcessor> HeldKeys;
	TSharedPtr<FBFCursorMoveFilter> CursorMoves;
	TSharedPtr<FBFCursorHolder> CursorHolder;
	FDelegateHandle ActivationHandle;
	TSet<EBFInputHoldReason> InputHoldReasons;
	TArray<FKey> LastMoveSources;
};
