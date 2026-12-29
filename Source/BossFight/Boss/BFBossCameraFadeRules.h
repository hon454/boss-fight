#pragma once

#include "CoreMinimal.h"

// The hidden values: 0 is drawn, 1 is hidden.
struct FBFBossCameraFade
{
	bool bHeadHides = false;
	float HeadHidden = 0.f;

	bool bTorsoHidesByTorso = false;
	bool bTorsoHidesByHead = false;
	float TorsoHidden = 0.f;

	bool bInsideTorso = false;
	float InsideTorso = 0.f;
};

struct FBFBossCameraFadeRange
{
	float HideDistance = 0.f;
	float ShowDistance = 0.f;
};

struct FBFBossCameraFadeTimes
{
	float HideSeconds = 0.f;
	float ShowSeconds = 0.f;
};

struct FBFBossCameraFadeParams
{
	FBFBossCameraFadeRange Head;
	FBFBossCameraFadeTimes HeadTimes;
	// The torso goes for a camera near the torso, and for one near the head, which leaves a hole in the chest when it goes.
	FBFBossCameraFadeRange TorsoByTorso;
	FBFBossCameraFadeRange TorsoByHead;
	FBFBossCameraFadeRange InsideTorso;
	FBFBossCameraFadeTimes TorsoTimes;
};

namespace BFBossCameraFadeRules
{
	// From Point to the surface of the tube through the spheres, whose radius goes evenly from one to the next. Negative inside.
	// Endless without spheres.
	BOSSFIGHT_API float DistanceToTube(TConstArrayView<FSphere> Tube, const FVector& Point);

	// Between the two distances of a range the fade goes on the way it was going. The distances are from the camera to the tubes.
	BOSSFIGHT_API FBFBossCameraFade Advance(const FBFBossCameraFade& Fade, float HeadDistance, float TorsoDistance, const FBFBossCameraFadeParams& Params, float DeltaSeconds);
}
