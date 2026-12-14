#include "UI/BFLockOnReticleSettings.h"

FBFLockOnReticleTiming UBFLockOnReticleSettings::GetTiming() const
{
	FBFLockOnReticleTiming Result;
	Result.AcquireSeconds = AcquireSeconds;
	Result.AcquireStartScale = AcquireStartScale;
	Result.AcquireStartOpacity = AcquireStartOpacity;
	Result.AcquireEaseExponent = AcquireEaseExponent;
	Result.ReleaseSeconds = ReleaseSeconds;
	return Result;
}
