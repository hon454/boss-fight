#pragma once

#include "Boss/BFBossPatternRules.h"
#include "Components/ActorComponent.h"
#include "Math/RandomStream.h"
#include "BFBossCombatComponent.generated.h"

class UBFBossAttackDefinition;
struct FAbilityEndedData;
struct FBFBossPattern;
class UBFBossCombatSettings;
class UBFBossLocomotionComponent;
class UBFBossPatternSet;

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

	bool StartAttack(const AActor* Target, const UBFBossAttackDefinition* Attack);
	// One tick of turning in place toward the target. Done once the target is inside the turn start angle.
	EBFBossStepResult StepTurn();
	// One tick of walking toward the target. Done once the boss stops at StopDistance or a turn takes over.
	EBFBossStepResult StepApproach(float StopDistance);

	// Rules and context for BFBossPatternRules. Cooldowns and dwell times are kept per attack, so a set passed in by the StateTree
	// finds its times. The set last passed to MakePatternContext is the one whose dwell times count from then on.
	TArray<FBFBossPatternRule> MakePatternRules(const UBFBossPatternSet& PatternSet, const AActor* Target) const;
	FBFBossPatternContext MakePatternContext(const UBFBossPatternSet& PatternSet, float Distance, float SignedYaw) const;
	// Rolls one pattern from the set and logs the reason. Null when none can start.
	const FBFBossPattern* ChoosePattern(const UBFBossPatternSet& PatternSet, const AActor* Target, float Distance, float SignedYaw);
	// Rolls a pattern for the target's current distance and angle and starts it. For cheats and tests.
	bool TryStartChosenAttack(const UBFBossPatternSet& PatternSet, AActor* Target);
	// Starts one pattern by name through the same StartAttack path the StateTree uses. For cheats and tests.
	bool StartPatternByName(const UBFBossPatternSet& PatternSet, FName PatternName, AActor* Target);

	float GetDwellSeconds(const UBFBossAttackDefinition* Attack) const;

	UFUNCTION(BlueprintCallable, Category = "Boss")
	bool IsAttacking() const;
	UFUNCTION(BlueprintCallable, Category = "Boss")
	void NotifyAttackEnded();
	UFUNCTION(BlueprintCallable, Category = "Boss")
	float BeginRecovery();
	UFUNCTION(BlueprintCallable, Category = "Boss")
	void FinishRecovery();
	UFUNCTION(BlueprintCallable, Category = "Boss")
	bool IsDead() const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<const UBFBossCombatSettings> Settings;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	void OnAbilityEnded(const FAbilityEndedData& Data);

	FRandomStream Random;
	int32 Seed = 0;
	TMap<TObjectKey<UBFBossAttackDefinition>, double> LastEndTimes;
	TWeakObjectPtr<const UBFBossAttackDefinition> InFlightAttack;
	TMap<TObjectKey<UBFBossAttackDefinition>, float> DwellSeconds;
	mutable TWeakObjectPtr<const UBFBossPatternSet> DwellPatternSet;
};
