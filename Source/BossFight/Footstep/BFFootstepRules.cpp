#include "Footstep/BFFootstepRules.h"

#include "Footstep/BFFootstepSettings.h"

namespace BFFootstepRules
{
	int32 FindCellIndex(TConstArrayView<FBFFootstepCell> Cells, EPhysicalSurface Surface, EBFFootstepStrength Strength)
	{
		int32 Fallback = INDEX_NONE;
		for (int32 Index = 0; Index < Cells.Num(); ++Index)
		{
			const FBFFootstepCell& Cell = Cells[Index];
			if (Cell.Strength != Strength)
			{
				continue;
			}
			if (Cell.Surface == Surface)
			{
				return Index;
			}
			if (Cell.Surface == SurfaceType_Default && Fallback == INDEX_NONE)
			{
				Fallback = Index;
			}
		}
		return Fallback;
	}

	int32 FindArmorCellIndex(TConstArrayView<FBFFootstepArmorCell> Cells, EBFFootstepStrength Strength)
	{
		return Cells.IndexOfByPredicate([Strength](const FBFFootstepArmorCell& Cell) { return Cell.Strength == Strength; });
	}

	int32 PickVariant(int32 Count, int32 Previous, float Random01)
	{
		if (Count <= 0)
		{
			return INDEX_NONE;
		}
		if (Count == 1)
		{
			return 0;
		}
		const float Random = FMath::Clamp(Random01, 0.f, 1.f);
		if (Previous < 0 || Previous >= Count)
		{
			return FMath::Min(FMath::FloorToInt32(Random * Count), Count - 1);
		}
		const int32 Pick = FMath::Min(FMath::FloorToInt32(Random * (Count - 1)), Count - 2);
		return Pick >= Previous ? Pick + 1 : Pick;
	}

	bool ShouldAcceptStep(double LastStepSeconds, double NowSeconds, float MinIntervalSeconds)
	{
		return LastStepSeconds < 0.0 || NowSeconds - LastStepSeconds + UE_KINDA_SMALL_NUMBER >= MinIntervalSeconds;
	}

	float PickVolumeDb(float BaseDb, float JitterDb, float Random01)
	{
		return BaseDb + (2.f * FMath::Clamp(Random01, 0.f, 1.f) - 1.f) * JitterDb;
	}

	float PickPitch(float Jitter, float Random01)
	{
		return 1.f + (2.f * FMath::Clamp(Random01, 0.f, 1.f) - 1.f) * Jitter;
	}

	float DbToGain(float Db)
	{
		return FMath::Pow(10.f, Db / 20.f);
	}

	float PitchToSemitones(float Pitch)
	{
		return Pitch > 0.f ? 12.f * FMath::Log2(Pitch) : 0.f;
	}
}
