#include "Boss/AI/BFBossConditionRules.h"

#include "Conditions/StateTreeConditionHelpers.h"

namespace BFBossConditionRules
{
	bool CompareAbsoluteAngle(float SignedAngle, UE::StateTree::EComparisonOperator Operator, float Threshold)
	{
		return UE::StateTree::Conditions::CompareNumbers<float>(FMath::Abs(SignedAngle), Threshold, Operator);
	}

	FVector GetDirectionFromFacing(const FRotator& Facing, float Degrees)
	{
		return FRotator(0.0, Facing.Yaw + Degrees, 0.0).Vector();
	}
}
