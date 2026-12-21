#include "Character/BFDeathRules.h"

namespace BFDeathRules
{
	float GetRestSeconds(float RestMontagePosition, float MontagePlayRate)
	{
		const float Position = FMath::Max(RestMontagePosition, 0.f);
		return MontagePlayRate > UE_KINDA_SMALL_NUMBER ? Position / MontagePlayRate : Position;
	}

	FBFDeathSequence MakeDeathSequence(float RestSeconds, float LieSeconds, float DissolveSeconds)
	{
		FBFDeathSequence Sequence;
		Sequence.RestSeconds = FMath::Max(RestSeconds, 0.f);
		Sequence.DissolveStartSeconds = Sequence.RestSeconds + FMath::Max(LieSeconds, 0.f);
		Sequence.DissolveEndSeconds = Sequence.DissolveStartSeconds + FMath::Max(DissolveSeconds, 0.f);
		return Sequence;
	}
}
