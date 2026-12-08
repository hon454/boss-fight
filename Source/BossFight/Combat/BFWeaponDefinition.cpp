#include "Combat/BFWeaponDefinition.h"

#include "Combat/BFAttackDefinition.h"

const UBFAttackDefinition* UBFWeaponDefinition::FindFirstAttack(const FGameplayTag& InputTag) const
{
	const TObjectPtr<const UBFAttackDefinition>* Attack = FirstAttacks.Find(InputTag);
	return Attack ? Attack->Get() : nullptr;
}
