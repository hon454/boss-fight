#pragma once

#include "Abilities/GameplayAbilityTypes.h"
#include "AbilitySystem/BFGameplayAbility.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFDamageApplication.h"
#include "BFMeleeAttackAbility.generated.h"

class UAbilityTask_PlayMontageAndWait;
class UBFHitSweepComponent;
class UBFWeaponDefinition;
class UGameplayEffect;

UCLASS()
class BOSSFIGHT_API UBFMeleeAttackAbility : public UBFGameplayAbility
{
	GENERATED_BODY()

public:
	UBFMeleeAttackAbility();

	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) override;

	const UBFAttackDefinition* GetCurrentAttack() const { return CurrentAttack; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack")
	EBFAttackInput AttackInput = EBFAttackInput::Light;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack", meta = (Categories = "State"))
	FGameplayTagContainer MontageWindowTags;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
	TSubclassOf<UGameplayEffect> DamageEffect;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stamina")
	TSubclassOf<UGameplayEffect> StaminaCostEffect;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	const UBFWeaponDefinition* GetWeaponDefinition() const;
	UBFHitSweepComponent* GetHitSweep() const;
	void StopHitWindow() const;
	void SpendStamina(const UBFAttackDefinition& Attack) const;
	EBFAttackHitResult ApplyDamage(UAbilitySystemComponent& TargetASC, const FHitResult* Hit) const;
	void ExecuteHitStop(UAbilitySystemComponent& TargetASC) const;
	FGameplayTag GetBoundInputTag() const;
	const UBFAttackDefinition* SelectNextAttack() const;
	bool StartAttack(const UBFAttackDefinition* Attack);
	void EndMontageTask();
	void ClearMontageWindowTags() const;
	void OpenMontageWindowsAtStart(const UBFAttackDefinition& Attack) const;
	void ListenForHits();

	UFUNCTION()
	void OnMontageCompleted();

	UFUNCTION()
	void OnMontageInterrupted();

	UFUNCTION()
	void OnHitEvent(FGameplayEventData Payload);

	UPROPERTY()
	TObjectPtr<const UBFAttackDefinition> CurrentAttack;

	UPROPERTY()
	TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;

	int32 ChainIndex = 0;
	bool bAttackerHitStopped = false;
};
