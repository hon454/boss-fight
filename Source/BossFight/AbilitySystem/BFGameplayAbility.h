#pragma once

#include "Abilities/GameplayAbility.h"
#include "BFGameplayAbility.generated.h"

UCLASS(Abstract)
class BOSSFIGHT_API UBFGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UBFGameplayAbility();
};
