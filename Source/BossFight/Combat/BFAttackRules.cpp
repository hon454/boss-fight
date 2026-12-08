#include "Combat/BFAttackRules.h"

namespace BFAttackRules
{
	const UBFAttackDefinition* SelectNextAttack(const UBFAttackDefinition* PreviousAttack, EBFAttackInput Input, const UBFAttackDefinition* FirstAttack)
	{
		const UBFAttackDefinition* NextAttack = PreviousAttack ? PreviousAttack->GetNextAttack(Input) : nullptr;
		return NextAttack ? NextAttack : FirstAttack;
	}

	TOptional<float> SelectAttackFacingYaw(const TOptional<float>& LockOnTargetYaw, const TOptional<float>& MoveInputYaw)
	{
		return LockOnTargetYaw.IsSet() ? LockOnTargetYaw : MoveInputYaw;
	}

	float TurnTowardAttackFacing(float CurrentYaw, float FacingYaw, float TurnRateYaw, float DeltaSeconds)
	{
		return FRotator::NormalizeAxis(FMath::FixedTurn(CurrentYaw, FacingYaw, TurnRateYaw * DeltaSeconds));
	}
}
