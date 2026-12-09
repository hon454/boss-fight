#pragma once

#include "CoreMinimal.h"

struct FBFDeathSequence
{
	float RestSeconds = 0.f;
	float DissolveStartSeconds = 0.f;
	float DissolveEndSeconds = 0.f;
	float RespawnSeconds = 0.f;
};

namespace BFDeathRules
{
	BOSSFIGHT_API float GetRestSeconds(float RestMontagePosition, float MontagePlayRate);
	BOSSFIGHT_API FBFDeathSequence MakeDeathSequence(float RestSeconds, float LieSeconds, float DissolveSeconds, float RespawnWaitSeconds);
}
