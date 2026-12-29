#pragma once

#include "Character/BFCharacterBase.h"
#include "Combat/BFTargetable.h"
#include "BFBossCharacter.generated.h"

class UBFBossAnimInstance;
class UBFBossAttackDefinition;
class UBFBossAttributeSet;
class UBFBossBodyPushOutComponent;
class UBFBossClawTrailComponent;
class UBFBossCombatComponent;
class UBFBossDeathFallComponent;
class UBFBossHitReactionSettings;
class UBFBossLocomotionComponent;
class UBFBossVoiceComponent;
class UBFBossWindComponent;
class UBFBossWoundComponent;
class UBFCombatAttributeSet;
class UBFHitSweepComponent;
class UBFLockOnPointSet;
class USkeletalMeshComponent;
class UMotionWarpingComponent;
class UStateTree;
class UStateTreeAIComponent;

UCLASS()
class BOSSFIGHT_API ABFBossCharacter : public ABFCharacterBase, public IBFTargetable
{
	GENERATED_BODY()

public:
	ABFBossCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boss")
	TObjectPtr<UStateTree> AIStateTree;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss")
	bool bStartAIOnBeginPlay = true;

	virtual TConstArrayView<FBFLockOnPoint> GetLockOnPoints() const override;
	virtual FVector SteadyLockOnPoint(FName BoneName, const FVector& Location) const override;

	UBFBossCombatComponent* GetCombat() const { return Combat; }
	UBFBossLocomotionComponent* GetLocomotion() const { return Locomotion; }
	UBFBossBodyPushOutComponent* GetBodyPushOut() const { return BodyPushOut; }
	// The tree component on the boss AI controller. Null while no boss AI controller possesses the boss.
	UStateTreeAIComponent* GetStateTreeAI() const;
	// Puts the boss back as it stood when play began, for a retry (ADR 0030). A running tree starts again from its first state.
	void ResetForRetry();
	// Wakes a dormant boss now, wherever the player is and whether or not it waits for its intro.
	void RequestAwaken() const;
	// Moves the awakening's montage to the time and plays it from there at the rate. False when the boss is not awakening.
	bool PlayAwakenFrom(float MontageSeconds, float PlayRate);
	// Leaves the awakening's montage where it is. Does nothing when the boss is not awakening.
	void SetAwakenPlayRate(float PlayRate);
	// Moves the sleep's montage so that this much is left of one of its rounds, which ends on the awakening's first pose. False when the boss is not
	// asleep.
	bool PlaySleepToEndIn(float Seconds);
	// Leaves the sleep's montage where it is. Does nothing when the boss is not asleep.
	void SetSleepPlayRate(float PlayRate);
	void SetEyes(float OpenAlpha, const FRotator& Look) const;
	// True while the tree runs in a state that grants the tag (Grant Tag task).
	bool IsInState(const FGameplayTag& StateTag) const;
	// Tells the hit reaction which parts the attack needs to be still, and when.
	void PrepareHitReaction(const UBFBossAttackDefinition& Attack) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On")
	TObjectPtr<const UBFLockOnPointSet> LockOnPoints;

	// Empty keeps the boss from flinching.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Reaction")
	TObjectPtr<const UBFBossHitReactionSettings> HitReaction;

protected:
	virtual void BeginPlay() override;
	virtual void HandleDamaged(const FGameplayEffectContextHandle& Context, float Damage) override;
	virtual void HandleOutOfHP(const FGameplayEffectContextHandle& Context, float Damage) override;

private:
	UBFBossAnimInstance* GetBossAnimInstance() const;
	void Flinch(const FGameplayEffectContextHandle& Context) const;
	// The montage of the boss's state. Null when the boss is not in the state or plays nothing.
	UAnimMontage* GetMontageIn(const FGameplayTag& StateTag) const;
	// Does nothing while the tree does not run: the engine warns about an event sent to a stopped tree.
	void SendStateTreeEvent(const FGameplayTag& EventTag) const;

	FTransform StartTransform;

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UBFCombatAttributeSet> CombatAttributes;

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UBFBossAttributeSet> BossAttributes;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss", meta = (AllowPrivateAccess = true))
	TObjectPtr<UBFHitSweepComponent> HitSweep;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss", meta = (AllowPrivateAccess = true))
	TObjectPtr<UBFBossLocomotionComponent> Locomotion;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss", meta = (AllowPrivateAccess = true))
	TObjectPtr<UBFBossCombatComponent> Combat;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss", meta = (AllowPrivateAccess = true))
	TObjectPtr<UBFBossBodyPushOutComponent> BodyPushOut;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss", meta = (AllowPrivateAccess = true))
	TObjectPtr<UBFBossDeathFallComponent> DeathFall;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss", meta = (AllowPrivateAccess = true))
	TObjectPtr<UBFBossClawTrailComponent> ClawTrail;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss", meta = (AllowPrivateAccess = true))
	TObjectPtr<UBFBossVoiceComponent> Voice;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss", meta = (AllowPrivateAccess = true))
	TObjectPtr<UBFBossWoundComponent> Wounds;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss", meta = (AllowPrivateAccess = true))
	TObjectPtr<UBFBossWindComponent> Wind;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss", meta = (AllowPrivateAccess = true))
	TObjectPtr<UMotionWarpingComponent> MotionWarping;

	// Never drawn. It throws the boss's shadow in the light that only the floor of Maps/Arena gets: the boss itself stays out of that light.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss", meta = (AllowPrivateAccess = true))
	TObjectPtr<USkeletalMeshComponent> FloorShadow;
};
