#include "Boss/BFFireResolutionRules.h"

#include "NiagaraDecalRendererProperties.h"

bool BFFireResolutionRules::IsDrawnAtThisResolution(const UNiagaraRendererProperties& Renderer)
{
	return !Renderer.IsA<UNiagaraDecalRendererProperties>();
}

bool BFFireResolutionRules::IsFireLeft(TConstArrayView<FBFFireEmitterState> Emitters)
{
	return Emitters.ContainsByPredicate([](const FBFFireEmitterState& Emitter) { return Emitter.bDrawnAtThisResolution && !Emitter.bComplete; });
}
