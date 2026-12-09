#pragma once

#include "AbilitySystem/BFGameplayAbility.h"
#include "Combat/BFAttackDefinition.h"
#include "BFGuardHitAbility.generated.h"

class UAnimMontage;

UCLASS()
class BOSSFIGHT_API UBFGuardHitAbility : public UBFGameplayAbility
{
	GENERATED_BODY()

public:
	UBFGuardHitAbility();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guard")
	TMap<EBFGuardHitSize, TObjectPtr<UAnimMontage>> GuardHitMontages;

	EBFGuardHitSize GetLastGuardHitSize() const { return LastGuardHitSize; }

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	UFUNCTION()
	void OnMontageEnded();

	EBFGuardHitSize LastGuardHitSize = EBFGuardHitSize::Small;
};
