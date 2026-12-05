#include "AbilitySystem/BFGameplayAbility.h"

UBFGameplayAbility::UBFGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalOnly;
}
