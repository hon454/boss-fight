#pragma once

#include "AbilitySystem/BFGameplayAbility.h"
#include "BFDeathAbility.generated.h"

class UAnimMontage;

UCLASS()
class BOSSFIGHT_API UBFDeathAbility : public UBFGameplayAbility
{
	GENERATED_BODY()

public:
	UBFDeathAbility();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death")
	TObjectPtr<UAnimMontage> DeathMontage;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
};
