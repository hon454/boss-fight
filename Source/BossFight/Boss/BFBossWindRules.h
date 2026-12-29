#pragma once

#include "Boss/BFBossWind.h"

// SourceArt/Authoring/Dragon/wind_field.py holds the same sum for the materials and the particles. Change both.
namespace BFBossWindRules
{
	// The materials and the particles read this many.
	inline constexpr int32 MaxGusts = 4;

	// How much of a wind from this high over the floor reaches it, from 0 to 1.
	BOSSFIGHT_API float GetHeightShare(const FBFBossWindHeight& Limits, double Height);
	// The gust starts on the floor under the source.
	BOSSFIGHT_API FBFBossWindGust MakeGust(const FBFBossWindShape& Shape, const FBFBossWindHeight& Limits, const FVector& Source, double FloorZ, const FVector& Facing);

	// The velocity of the air at the place, in cm/s. It is level.
	BOSSFIGHT_API FVector GetWind(const FBFBossWindGust& Gust, const FBFBossWindWave& Wave, const FVector& Location);
	BOSSFIGHT_API FVector GetWind(TConstArrayView<FBFBossWindGust> Gusts, const FBFBossWindWave& Wave, const FVector& Location);

	BOSSFIGHT_API bool IsOver(const FBFBossWindGust& Gust, const FBFBossWindWave& Wave);
	BOSSFIGHT_API void Advance(TArray<FBFBossWindGust>& Gusts, const FBFBossWindWave& Wave, float DeltaSeconds);
	// The oldest gust makes room when there are MaxGusts already.
	BOSSFIGHT_API void Add(TArray<FBFBossWindGust>& Gusts, const FBFBossWindGust& Gust);
}
