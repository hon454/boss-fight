#pragma once

#include "Character/BFCharacterBase.h"
#include "Combat/BFTargetable.h"
#include "BFBossCharacter.generated.h"

class UBFBossAttributeSet;
class UBFBossBodyPushOutComponent;
class UBFBossCombatComponent;
class UBFBossLocomotionComponent;
class UBFCombatAttributeSet;
class UBFHitSweepComponent;
class UBFLockOnPointSet;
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

	UBFBossCombatComponent* GetCombat() const { return Combat; }
	UBFBossLocomotionComponent* GetLocomotion() const { return Locomotion; }
	UBFBossBodyPushOutComponent* GetBodyPushOut() const { return BodyPushOut; }
	// The tree component on the boss AI controller. Null while no boss AI controller possesses the boss.
	UStateTreeAIComponent* GetStateTreeAI() const;
	// Puts the boss back as it stood when play began, for a retry (ADR 0030). A running tree starts again from its first state.
	void ResetForRetry();
	// Wakes a dormant boss now, wherever the player is and whether or not it waits for its intro.
	void RequestAwaken() const;
	// Cuts the awakening short: the montage stops without a blend, so the tree sees the awakening as finished and goes to the fight.
	// False when the boss is not awakening.
	bool EndAwakenNow();
	// Moves the awakening's montage to the time. False when the boss is not awakening.
	bool JumpAwakenTo(float MontageSeconds);
	bool IsInState(FName StateName) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On")
	TObjectPtr<const UBFLockOnPointSet> LockOnPoints;

protected:
	virtual void BeginPlay() override;
	virtual void HandleDamaged(const FGameplayEffectContextHandle& Context, float Damage) override;
	virtual void HandleOutOfHP(const FGameplayEffectContextHandle& Context, float Damage) override;

private:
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
	TObjectPtr<UMotionWarpingComponent> MotionWarping;
};
