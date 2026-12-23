#pragma once

#include "CoreMinimal.h"
#include "StateTreeTypes.h"

namespace BFBossConditionRules
{
	// Compares the size of a signed angle with a threshold: the side of the target does not matter, only how far off it is.
	BOSSFIGHT_API bool CompareAbsoluteAngle(float SignedAngle, UE::StateTree::EComparisonOperator Operator, float Threshold);

	// The level unit direction this many degrees to the right of where the body faces.
	BOSSFIGHT_API FVector GetDirectionFromFacing(const FRotator& Facing, float Degrees);
}
