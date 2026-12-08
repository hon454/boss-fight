#pragma once

#include "Abilities/GameplayAbility.h"
#include "BFGameplayAbility.generated.h"

UCLASS(Abstract)
class BOSSFIGHT_API UBFGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UBFGameplayAbility();

	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input Buffer", meta = (Categories = "State"))
	FGameplayTagContainer InputBufferBlockingTags;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input Buffer", meta = (Categories = "State.CancelWindow"))
	FGameplayTag InputCancelWindowTag;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input Buffer", meta = (Categories = "State.InputWindow"))
	FGameplayTag InputWindowTag;

protected:
	static bool IsStaminaCostWaived(const FGameplayAbilityActorInfo* ActorInfo);
	static bool AreSpentAttributesAboveZero(const UGameplayEffect* Effect, const FGameplayAbilityActorInfo* ActorInfo);
};
