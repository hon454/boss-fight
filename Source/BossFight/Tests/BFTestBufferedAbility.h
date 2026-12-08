#pragma once

#if WITH_EDITOR

#include "Tests/BFTestInputAbility.h"
#include "BFTestBufferedAbility.generated.h"

UCLASS(NotBlueprintable, HideDropdown)
class UBFTestBufferedAbility : public UBFTestInputAbility
{
	GENERATED_BODY()

public:
	UBFTestBufferedAbility();

	bool bCanPayCost = true;

	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
};

UCLASS(NotBlueprintable, HideDropdown)
class UBFTestBufferedDodgeAbility : public UBFTestBufferedAbility
{
	GENERATED_BODY()

public:
	UBFTestBufferedDodgeAbility();
};

#endif
