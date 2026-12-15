#include "UI/BFBossHealthBarRules.h"

namespace BFBossHealthBarRules
{
	bool IsDelayedFillVisible(float Fill, float DelayedFill)
	{
		return DelayedFill > Fill + UE_KINDA_SMALL_NUMBER;
	}

	bool ShouldShow(bool bEngaged, bool bDead, float Fill, float DelayedFill)
	{
		if (!bEngaged)
		{
			return false;
		}
		return !bDead || IsDelayedFillVisible(Fill, DelayedFill);
	}

	float AdvanceOpacity(float Opacity, bool bShow, float DeltaSeconds, float FadeSeconds)
	{
		const float Target = bShow ? 1.f : 0.f;
		if (FadeSeconds <= 0.f)
		{
			return Target;
		}
		const float Step = FMath::Max(DeltaSeconds, 0.f) / FadeSeconds;
		return bShow ? FMath::Min(Target, Opacity + Step) : FMath::Max(Target, Opacity - Step);
	}
}
