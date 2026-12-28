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
	// Start of the first interval FindAttackIntervals returns, or -1 when the montage has none. Facing locks ahead of it, so an
	// attack that hits only through projectiles (a breath) still locks and turns at its hit tracking rate while it emits.
	static float FindFirstAttackStart(const UAnimMontage& Montage);
	// Montage-second intervals in which the attack can hit: hit windows and projectile emission windows, in montage order.
	static void FindAttackIntervals(const UAnimMontage& Montage, TArray<FFloatInterval>& OutIntervals);
	// The montage seconds that the attack's optional link leaves out when it is taken. Empty without a link.
	static FFloatInterval FindLinkGap(const UBFBossAttackDefinition& Attack);
	// True when a roll between 0 and 1 takes a link of the chance.
	static bool TakesOptionalLink(float Chance, float Roll) { return Roll < Chance; }

#if !UE_BUILD_SHIPPING
	// For the fight bot.
	const UBFBossAttackDefinition* GetCurrentAttack() const { return CurrentAttack; }
#endif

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
