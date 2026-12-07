#include "Character/BFPlayerMovementSettings.h"

const FBFLocomotionStopSettings& UBFPlayerMovementSettings::GetStopSettings(EBFLocomotionGait Gait) const
{
	switch (Gait)
	{
	case EBFLocomotionGait::Walk:
		return WalkStop;
	case EBFLocomotionGait::Sprint:
		return SprintStop;
	default:
		return RunStop;
	}
}
