#pragma once

#include "AbilitySystem/BFGameplayAbility.h"
#include "Combat/BFHitDirection.h"
#include "BFHitReactionAbility.generated.h"

class UAnimMontage;

UCLASS()
class BOSSFIGHT_API UBFHitReactionAbility : public UBFGameplayAbility
{
	GENERATED_BODY()

public:
	UBFHitReactionAbility();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Reaction")
	TMap<EBFHitDirection, TObjectPtr<UAnimMontage>> HitReactionMontages;

	EBFHitDirection GetLastHitDirection() const { return LastHitDirection; }

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	EBFHitDirection SelectDirection(const AActor& Avatar, const AActor* Attacker) const;

	UFUNCTION()
	void OnMontageEnded();

	EBFHitDirection LastHitDirection = EBFHitDirection::Front;
};
