#include "Combat/BFLockOnSettings.h"

FBFLockOnSwitchInputSettings UBFLockOnSettings::GetSwitchInputSettings() const
{
	FBFLockOnSwitchInputSettings Result;
	Result.StickThreshold = SwitchStickThreshold;
	Result.StickRearmThreshold = SwitchStickRearmThreshold;
	Result.MouseYawDegrees = SwitchMouseYawDegrees;
	Result.MouseWindowSeconds = SwitchMouseWindowSeconds;
	Result.IntervalSeconds = SwitchIntervalSeconds;
	return Result;
}
