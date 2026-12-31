#pragma once

#include "CoreMinimal.h"

class UNiagaraRendererProperties;

struct FBFFireEmitterState
{
	bool bDrawnAtThisResolution = false;
	bool bComplete = false;
};

namespace BFFireResolutionRules
{
	// False for the soot: decals are not drawn at this resolution, and they stay on the floor for seconds after the fire.
	BOSSFIGHT_API bool IsDrawnAtThisResolution(const UNiagaraRendererProperties& Renderer);

	BOSSFIGHT_API bool IsFireLeft(TConstArrayView<FBFFireEmitterState> Emitters);
}
