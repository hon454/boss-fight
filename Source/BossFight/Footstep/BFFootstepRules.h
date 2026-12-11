#pragma once

#include "Chaos/ChaosEngineInterface.h"
#include "CoreMinimal.h"
#include "Footstep/BFFootstepTypes.h"

struct FBFFootstepArmorCell;
struct FBFFootstepCell;

namespace BFFootstepRules
{
	BOSSFIGHT_API int32 FindCellIndex(TConstArrayView<FBFFootstepCell> Cells, EPhysicalSurface Surface, EBFFootstepStrength Strength);
	BOSSFIGHT_API int32 FindArmorCellIndex(TConstArrayView<FBFFootstepArmorCell> Cells, EBFFootstepStrength Strength);
	BOSSFIGHT_API int32 PickVariant(int32 Count, int32 Previous, float Random01);
	BOSSFIGHT_API bool ShouldAcceptStep(double LastStepSeconds, double NowSeconds, float MinIntervalSeconds);
	BOSSFIGHT_API float PickVolumeDb(float BaseDb, float JitterDb, float Random01);
	BOSSFIGHT_API float PickPitch(float Jitter, float Random01);
	BOSSFIGHT_API float DbToGain(float Db);
	BOSSFIGHT_API float PitchToSemitones(float Pitch);
}
