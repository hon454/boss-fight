#pragma once

#include "AbilitySystem/BFGameplayAbility.h"
#include "BFGuardBreakAbility.generated.h"

class UAnimMontage;

UCLASS()
class BOSSFIGHT_API UBFGuardBreakAbility : public UBFGameplayAbility
{
	GENERATED_BODY()

public:
	UBFGuardBreakAbility();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guard")
	TObjectPtr<UAnimMontage> GuardBreakMontage;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	UFUNCTION()
	void OnMontageEnded();
};
