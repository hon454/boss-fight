#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

class UInputAction;
struct FEnhancedActionKeyMapping;

namespace BFHeldKeyRules
{
	// The keys a restart keeps inert while they are held: the digital keys of Boolean actions, each once. Movement (Axis2D) is left out,
	// keys and stick both: a move key moves again once it repeats, as the stick goes on. Analog keys are left out too: they have no press.
	// The keys of LiveAction, if any, are left out as well.
	BOSSFIGHT_API TArray<FKey> FindButtonKeys(TConstArrayView<FEnhancedActionKeyMapping> Mappings, const UInputAction* LiveAction = nullptr);
	// The digital keys of one action, each once.
	BOSSFIGHT_API TArray<FKey> FindActionKeys(TConstArrayView<FEnhancedActionKeyMapping> Mappings, const UInputAction& Action);
	// What moves the pawn while the Move action has a value: the digital keys that are pressed, or the action's sticks when none is.
	BOSSFIGHT_API TArray<FKey> FindMoveSources(TConstArrayView<FEnhancedActionKeyMapping> Mappings, const UInputAction& MoveAction, TFunctionRef<bool(const FKey&)> IsPressed);
}
