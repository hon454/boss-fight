#pragma once

#include "CoreMinimal.h"

enum class EBFHUDHideReason : uint8
{
	Pause,
	Result,
	Intro
};

// Why the fight HUD is hidden now. It shows when no reason is left, in whatever order they come and go.
struct BOSSFIGHT_API FBFHUDHideReasons
{
	// True when this hides or shows the HUD: the first reason came, or the last one went.
	bool Set(EBFHUDHideReason Reason, bool bHide);
	bool Has(EBFHUDHideReason Reason) const;
	bool IsHidden() const { return Reasons != 0; }

private:
	uint8 Reasons = 0;
};
