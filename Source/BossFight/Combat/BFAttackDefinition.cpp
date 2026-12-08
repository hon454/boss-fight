#include "Combat/BFAttackDefinition.h"

const UBFAttackDefinition* UBFAttackDefinition::GetNextAttack(EBFAttackInput Input) const
{
	switch (Input)
	{
	case EBFAttackInput::Light:
		return NextLightAttack;
	case EBFAttackInput::Heavy:
		return NextHeavyAttack;
	}
	return nullptr;
}
