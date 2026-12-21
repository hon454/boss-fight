#include "UI/BFMenuSoundSettings.h"

const FBFMenuSoundStyle& UBFMenuSoundSettings::GetStyle(EBFMenuSound Which) const
{
	switch (Which)
	{
	case EBFMenuSound::Open:
		return Open;
	case EBFMenuSound::Move:
		return Move;
	case EBFMenuSound::Confirm:
		return Confirm;
	case EBFMenuSound::Cancel:
		return Cancel;
	}
	checkNoEntry();
	return Cancel;
}
