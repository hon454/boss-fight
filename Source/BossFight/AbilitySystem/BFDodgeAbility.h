#pragma once

#include "AbilitySystem/BFGameplayAbility.h"
#include "BFDodgeAbility.generated.h"

class UAnimMontage;

UCLASS()
class BOSSFIGHT_API UBFDodgeAbility : public UBFGameplayAbility
{
	GENERATED_BODY()

public:
	UBFDodgeAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dodge")
	TObjectPtr<UAnimMontage> DodgeMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dodge")
	bool bTurnToMoveInput = false;

private:
	void TurnToMoveInput(AActor& Avatar) const;

	UFUNCTION()
	void OnMontageEnded();
};
