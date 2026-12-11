#pragma once

#include "Boss/BFBossPatternRules.h"
#include "Components/ActorComponent.h"
#include "Math/RandomStream.h"
#include "BFBossCombatComponent.generated.h"

class UBFBossAttackDefinition;
struct FAbilityEndedData;
class UBFBossCombatSettings;
class UBFBossLocomotionComponent;

// Result of one tick of a multi-frame boss step. StateTree tasks and cheats both drive these.
enum class EBFBossStepResult : uint8
{
	Running,
	Done,
	Failed
};

UCLASS(ClassGroup = Boss, meta = (BlueprintSpawnableComponent))
class BOSSFIGHT_API UBFBossCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBFBossCombatComponent();

	UFUNCTION(BlueprintCallable, Category = "Boss")
	AActor* GetTarget() const;
	UBFBossLocomotionComponent* GetLocomotion() const;
	const UBFBossCombatSettings* GetSettings() const { return Settings; }

	const UBFBossAttackDefinition* ChooseAttack(const AActor* Target);
	bool StartAttack(const AActor* Target, const UBFBossAttackDefinition* Attack);
	UFUNCTION(BlueprintCallable, Category = "Boss")
	bool TryStartChosenAttack(AActor* Target);
	// Starts one pattern by name through the same StartAttack path the StateTree uses. For cheats and tests.
	bool StartPatternByName(FName PatternName, AActor* Target);
	// One tick of walking toward the target. Done once a pattern can start, the boss arrives, or a turn takes over.
	EBFBossStepResult StepApproach();
	// One tick of turning in place toward the target. Done once the target is inside the turn start angle.
	EBFBossStepResult StepTurn();

	UFUNCTION(BlueprintCallable, Category = "Boss")
	bool IsAttacking() const;
	UFUNCTION(BlueprintCallable, Category = "Boss")
	bool HasEligiblePattern() const;
	UFUNCTION(BlueprintCallable, Category = "Boss")
	bool NeedsTurn() const;
	UFUNCTION(BlueprintCallable, Category = "Boss")
	bool NeedsApproach() const;
	UFUNCTION(BlueprintCallable, Category = "Boss")
	bool NeedsRecovery() const { return bNeedsRecovery && !IsDead(); }
	UFUNCTION(BlueprintCallable, Category = "Boss")
	void NotifyAttackEnded();
	UFUNCTION(BlueprintCallable, Category = "Boss")
	float BeginRecovery();
	UFUNCTION(BlueprintCallable, Category = "Boss")
	void FinishRecovery();
	UFUNCTION(BlueprintCallable, Category = "Boss")
	float GetApproachStopDistance() const;
	UFUNCTION(BlueprintCallable, Category = "Boss")
	bool IsDead() const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<const UBFBossCombatSettings> Settings;

protected:
	virtual void BeginPlay() override;

private:
	TArray<FBFBossPatternRule> MakeRules(const AActor* Target) const;
	FBFBossPatternContext MakeContext(const AActor* Target) const;

	void OnAbilityEnded(const FAbilityEndedData& Data);

	FRandomStream Random;
	int32 Seed = 0;
	TArray<double> LastUsedTimes;
	int32 InFlightPattern = INDEX_NONE;
	bool bNeedsRecovery = false;
};
