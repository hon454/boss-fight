#pragma once

#include "CoreMinimal.h"

struct FBFBossCameraFade
{
	bool bHiding = false;
	// 0 is drawn, 1 is hidden.
	float Hidden = 0.f;
};

struct FBFBossCameraFadeParams
{
	float HideDistance = 0.f;
	float ShowDistance = 0.f;
	float HideSeconds = 0.f;
	float ShowSeconds = 0.f;
};

namespace BFBossCameraFadeRules
{
	// From Point to the surface of the tube through the spheres, whose radius goes evenly from one to the next. Negative inside.
	// Endless without spheres.
	BOSSFIGHT_API float DistanceToTube(TConstArrayView<FSphere> Tube, const FVector& Point);

	// Between the two distances the fade goes on the way it was going.
	BOSSFIGHT_API FBFBossCameraFade Advance(const FBFBossCameraFade& Fade, float Distance, const FBFBossCameraFadeParams& Params, float DeltaSeconds);
}
