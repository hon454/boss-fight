#pragma once

#include "AbilitySystem/BFGameplayAbility.h"
#include "Character/BFDeathRules.h"
#include "BFDeathAbility.generated.h"

class UAnimInstance;
class UAnimMontage;
struct FBranchingPointNotifyPayload;

UCLASS()
class BOSSFIGHT_API UBFDeathAbility : public UBFGameplayAbility
{
	GENERATED_BODY()

public:
	UBFDeathAbility();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death")
	TObjectPtr<UAnimMontage> DeathMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death")
	FName RestNotifyName;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	UFUNCTION()
	void OnMontageNotifyBegin(FName NotifyName, const FBranchingPointNotifyPayload& Payload);

	TOptional<float> FindRestMontagePosition() const;
	void StartRestSequence(const TCHAR* Trigger);
	void StartDissolve();
	void UnbindMontageNotify();
	double GetWorldSeconds() const;

	TWeakObjectPtr<UAnimInstance> BoundAnimInstance;
	FBFDeathSequence Sequence;
	FTimerHandle DissolveTimer;
	double ActivatedAt = 0.0;
	bool bRested = false;
	bool bDissolving = false;
};
