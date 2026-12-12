#pragma once

#include "CoreMinimal.h"
#include "StateTreeTypes.h"

namespace BFBossConditionRules
{
	// Compares the size of a signed angle with a threshold: the side of the target does not matter, only how far off it is.
	BOSSFIGHT_API bool CompareAbsoluteAngle(float SignedAngle, UE::StateTree::EComparisonOperator Operator, float Threshold);
}
