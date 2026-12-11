#pragma once

#include "AbilitySystem/BFGameplayAbility.h"
#include "Combat/BFHitDirection.h"
#include "Combat/BFHitGrade.h"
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

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Reaction|Grades")
	TObjectPtr<UAnimMontage> SmallBlowMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Reaction|Grades")
	TMap<EBFHitDirection, TObjectPtr<UAnimMontage>> LargeBlowMontages;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Reaction|Grades")
	TObjectPtr<UAnimMontage> FaceplantMontage;

	UAnimMontage* FindMontage(EBFHitGrade Grade, EBFHitDirection Direction) const;

	EBFHitDirection GetLastHitDirection() const { return LastHitDirection; }
	EBFHitGrade GetLastHitGrade() const { return LastHitGrade; }

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	EBFHitDirection SelectDirection(const AActor& Avatar, const AActor* Attacker) const;

	UFUNCTION()
	void OnMontageEnded();

	EBFHitDirection LastHitDirection = EBFHitDirection::Front;
	EBFHitGrade LastHitGrade = EBFHitGrade::Stagger;
};
