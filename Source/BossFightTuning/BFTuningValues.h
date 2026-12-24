#pragma once

#include "CoreMinimal.h"

struct FGameplayAttribute;
class AActor;
class UAbilitySystemComponent;

// What the cheats and the tuned attributes do to the vitals of a character.
namespace BFTuningValues
{
	BOSSFIGHTTUNING_API UAbilitySystemComponent* FindAbilitySystem(const AActor* Actor);
	BOSSFIGHTTUNING_API bool IsDead(const UAbilitySystemComponent& ASC);

	// Keeps the share of HP or Stamina that is left. A dead character stays at 0.
	BOSSFIGHTTUNING_API void SetMax(UAbilitySystemComponent& ASC, const FGameplayAttribute& Max, const FGameplayAttribute& Current, float NewMax);
	// False for a dead character. Living HP does not go below 1: that would leave a character without HP that nobody killed.
	BOSSFIGHTTUNING_API bool SetHP(UAbilitySystemComponent& ASC, float NewHP);
	BOSSFIGHTTUNING_API bool SetStamina(UAbilitySystemComponent& ASC, float NewStamina);
	// The same way out of HP as from a killing blow, without an attack.
	BOSSFIGHTTUNING_API void Kill(UAbilitySystemComponent& ASC);
}
