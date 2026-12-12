#include "Boss/AI/BFBossConditionRules.h"

#include "Conditions/StateTreeConditionHelpers.h"

namespace BFBossConditionRules
{
	bool CompareAbsoluteAngle(float SignedAngle, UE::StateTree::EComparisonOperator Operator, float Threshold)
	{
		return UE::StateTree::Conditions::CompareNumbers<float>(FMath::Abs(SignedAngle), Threshold, Operator);
	}
}
