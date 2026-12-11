#pragma once

#include "AbilitySystem/BFGameplayAbility.h"
#include "UObject/ObjectKey.h"
#include "BFBossAttackAbility.generated.h"

class UBFAbilityTask_PlayMontageWithWindows;
class UBFBossAttackDefinition;
class UBFBossLocomotionComponent;
class UBFHitSweepComponent;

UCLASS()
class BOSSFIGHT_API UBFBossAttackAbility : public UBFGameplayAbility
{
	GENERATED_BODY()

public:
	UBFBossAttackAbility();

	static float FindFirstHitWindowStart(const UAnimMontage& Montage);

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	UBFHitSweepComponent* GetHitSweep() const;
	UBFBossLocomotionComponent* GetLocomotion() const;

	UFUNCTION()
	void OnMontageCompleted();

	UFUNCTION()
	void OnMontageInterrupted();

	UFUNCTION()
	void OnHitEvent(FGameplayEventData Payload);

	UPROPERTY()
	TObjectPtr<const UBFBossAttackDefinition> CurrentAttack;

	UPROPERTY()
	TObjectPtr<UBFAbilityTask_PlayMontageWithWindows> MontageTask;

	// Actors the current hit window already damaged. Each window of a montage keeps its own list, so a target caught
	// by two swings takes damage from each; within one window a target takes damage once.
	TSet<TObjectKey<AActor>> DamagedActors;

	// The hit sweep's window serial that DamagedActors belongs to.
	int32 DamagedWindowSerial = INDEX_NONE;

	// The hit sweep's window serial when this activation started. The first window it opens is serial + 1.
	int32 ActivationWindowSerial = 0;
};
