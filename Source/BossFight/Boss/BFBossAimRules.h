#pragma once

#include "CoreMinimal.h"

struct FBFBossAim;

namespace BFBossAimRules
{
	// Where the root must be at the end of the aim's window. ClipEnd is where the clip alone takes it. Room tells how far the root may go from a
	// place in a direction; it limits only a way longer than the clip's.
	BOSSFIGHT_API FTransform PlanEnd(const FBFBossAim& Aim, const FTransform& ClipEnd, const FVector& Target, TFunctionRef<float(const FVector& Start, const FVector& Direction)> Room);
}
