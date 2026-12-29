#include "Boss/BFBossWindSettings.h"

const FBFBossWindShape& UBFBossWindSettings::GetShape(EBFBossWind Kind) const
{
	switch (Kind)
	{
	case EBFBossWind::Landing:
		return Landing;
	case EBFBossWind::Roar:
		return Roar;
	case EBFBossWind::Dive:
		return Dive;
	default:
		return WingBeat;
	}
}
