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

FBFLockOnYawDeadZoneSettings UBFLockOnSettings::GetYawDeadZoneSettings() const
{
	FBFLockOnYawDeadZoneSettings Result;
	Result.CenterX = YawDeadZoneCenterX;
	Result.CloseHalfWidth = YawDeadZoneCloseHalfWidth;
	Result.FarHalfWidth = YawDeadZoneFarHalfWidth;
	Result.CloseDistance = YawDeadZoneCloseDistance;
	Result.FarDistance = YawDeadZoneFarDistance;
	Result.SoftWidth = YawDeadZoneSoftWidth;
	return Result;
}
