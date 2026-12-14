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
class UStateTreeComponent;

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

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On")
	TObjectPtr<const UBFLockOnPointSet> LockOnPoints;

protected:
	virtual void BeginPlay() override;
	virtual void HandleOutOfHP(const FGameplayEffectContextHandle& Context, float Damage) override;

private:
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
	TObjectPtr<UStateTreeComponent> StateTree;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss", meta = (AllowPrivateAccess = true))
	TObjectPtr<UMotionWarpingComponent> MotionWarping;
};
