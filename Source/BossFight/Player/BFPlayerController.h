#pragma once

#include "GameFramework/PlayerController.h"
#include "BFPlayerController.generated.h"

class FBFHeldKeyInputProcessor;

UCLASS()
class BOSSFIGHT_API ABFPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ABFPlayerController();

	// The buttons held now do nothing until they are let go and pressed again, as after the retry from a death (Q-012). The pause menu's
	// restart calls it while the world still stands. Only keys of Boolean actions are kept (BFHeldKeyRules). Flushing the pressed keys
	// takes the held keys off the player input, so nothing starts anew when the world runs again. The stick goes on moving. A keyboard
	// move key moves again once it repeats or is pressed again.
	void KeepHeldButtonsInert();

	// For the tests: the key is held and kept inert.
	bool IsKeyKeptInert(const FKey& Key) const;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

protected:
	virtual void BeginPlay() override;

private:
	TSharedPtr<FBFHeldKeyInputProcessor> HeldKeys;
};
