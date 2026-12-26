#pragma once

#include "GameplayEffect.h"
#include "BFTagCooldownEffect.generated.h"

class UAbilitySystemComponent;

// Grants one tag for a time. The caller gives both: the tag as a dynamic granted tag, the time as SetByCaller.Duration.
UCLASS()
class BOSSFIGHT_API UBFTagCooldownEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UBFTagCooldownEffect();

	// No time takes the tag off, whatever is left of it.
	static void Apply(UAbilitySystemComponent& ASC, const FGameplayTag& Tag, float Seconds);
};
