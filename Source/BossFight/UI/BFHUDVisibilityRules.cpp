#include "UI/BFHUDVisibilityRules.h"

namespace BFHUDVisibility
{
	uint8 ToBit(EBFHUDHideReason Reason)
	{
		return static_cast<uint8>(1 << static_cast<uint8>(Reason));
	}
}

bool FBFHUDHideReasons::Set(EBFHUDHideReason Reason, bool bHide)
{
	const bool bWasHidden = IsHidden();
	if (bHide)
	{
		Reasons |= BFHUDVisibility::ToBit(Reason);
	}
	else
	{
		Reasons &= ~BFHUDVisibility::ToBit(Reason);
	}
	return bWasHidden != IsHidden();
}

bool FBFHUDHideReasons::Has(EBFHUDHideReason Reason) const
{
	return (Reasons & BFHUDVisibility::ToBit(Reason)) != 0;
}
