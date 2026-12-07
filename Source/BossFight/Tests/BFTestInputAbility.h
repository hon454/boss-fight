#pragma once

#if WITH_EDITOR

#include "AbilitySystem/BFGameplayAbility.h"
#include "BFTestInputAbility.generated.h"

UCLASS(NotBlueprintable, HideDropdown)
class UBFTestInputAbility : public UBFGameplayAbility
{
	GENERATED_BODY()

public:
	int32 ActivationCount = 0;
	int32 InputPressedCount = 0;
	int32 InputReleasedCount = 0;

	virtual void InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) override;
	virtual void InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) override;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
};

#endif
