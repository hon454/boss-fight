#pragma once

#include "Templates/SubclassOf.h"

class UAbilitySystemComponent;
class UBFAttackDefinition;
class UGameplayEffect;
struct FHitResult;

enum class EBFAttackHitResult : uint8
{
	Negated,
	Guarded,
	Hit
};

namespace BFDamageApplication
{
	// bGuardedFromAnySide lets a guard block the blow whichever way the target faces.
	BOSSFIGHT_API EBFAttackHitResult ApplyAttackDamage(UAbilitySystemComponent& SourceASC, UAbilitySystemComponent& TargetASC, TSubclassOf<UGameplayEffect> DamageEffect,
		const UBFAttackDefinition& Attack, float Level, const FHitResult* Hit, bool bGuardedFromAnySide = false);
}
