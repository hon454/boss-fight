#pragma once

#include "Combat/BFAttackDefinition.h"

namespace BFAttackRules
{
	BOSSFIGHT_API const UBFAttackDefinition* SelectNextAttack(const UBFAttackDefinition* PreviousAttack, EBFAttackInput Input, const UBFAttackDefinition* FirstAttack);
	BOSSFIGHT_API TOptional<float> SelectAttackFacingYaw(const TOptional<float>& LockOnTargetYaw, const TOptional<float>& MoveInputYaw);
	BOSSFIGHT_API float TurnTowardAttackFacing(float CurrentYaw, float FacingYaw, float TurnRateYaw, float DeltaSeconds);
}
