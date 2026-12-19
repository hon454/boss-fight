#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

struct FEnhancedActionKeyMapping;

namespace BFHeldKeyRules
{
	// The keys a restart keeps inert while they are held: the digital keys of Boolean actions, each once. Movement (Axis2D) is left out,
	// keys and stick both: a move key moves again once it repeats, as the stick goes on. Analog keys are left out too: they have no press.
	BOSSFIGHT_API TArray<FKey> FindButtonKeys(TConstArrayView<FEnhancedActionKeyMapping> Mappings);
}
