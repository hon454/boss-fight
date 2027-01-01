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

FBFTurnInPlaceSettings UBFPlayerMovementSettings::GetTurnInPlaceSettings() const
{
	FBFTurnInPlaceSettings Settings;
	Settings.StartAngle = TurnInPlaceAngle;
	Settings.HalfTurnClipAngle = HalfTurnClipAngle;
	Settings.QuarterTurnSeconds = QuarterTurnSeconds;
	Settings.HalfTurnSeconds = HalfTurnSeconds;
	Settings.ClipSeconds = TurnInPlaceClipSeconds;
	Settings.SprintStopDelaySeconds = SprintStopTurnDelaySeconds;
	return Settings;
}

const FBFTurnInPlaceClip& UBFPlayerMovementSettings::GetTurnInPlaceClip(const FBFTurnInPlace& Turn) const
{
	if (Turn.bHalfTurn)
	{
		return Turn.bRight ? HalfTurnRight : HalfTurnLeft;
	}
	return Turn.bRight ? QuarterTurnRight : QuarterTurnLeft;
}
