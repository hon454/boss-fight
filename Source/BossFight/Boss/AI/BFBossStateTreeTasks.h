#pragma once

#include "StateTreeExecutionContext.h"
#include "StateTreeTaskBase.h"
#include "BFBossStateTreeTasks.generated.h"

class ABFBossCharacter;
class UBFBossAttackDefinition;
class UBFBossCombatSettings;
class UBFBossLocomotionSettings;
class UBFBossPatternSet;

USTRUCT()
struct FBFStateTreeBossTargetInfoInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<ABFBossCharacter> Boss;

	UPROPERTY(VisibleAnywhere, Category = "Output")
	TObjectPtr<AActor> Target;

	UPROPERTY(VisibleAnywhere, Category = "Output", meta = (Units = "cm"))
	float Distance = 0.f;

	// Negative on the boss's left, positive on its right.
	UPROPERTY(VisibleAnywhere, Category = "Output", meta = (Units = "deg"))
	float SignedAngle = 0.f;

	UPROPERTY(VisibleAnywhere, Category = "Output")
	TObjectPtr<const UBFBossCombatSettings> Combat;

	UPROPERTY(VisibleAnywhere, Category = "Output")
	TObjectPtr<const UBFBossLocomotionSettings> Locomotion;
};

// Global task: the boss's target, its distance and signed angle and the boss's two settings assets, every tick.
USTRUCT(meta = (DisplayName = "Boss Target Info", Category = "Boss"))
struct FBFStateTreeTask_BossTargetInfo : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFStateTreeBossTargetInfoInstanceData;

	FBFStateTreeTask_BossTargetInfo();

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};

USTRUCT()
struct FBFStateTreeSelectPatternInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<ABFBossCharacter> Boss;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UBFBossPatternSet> PatternSet;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<AActor> Target;

	UPROPERTY(EditAnywhere, Category = "Input", meta = (Units = "cm"))
	float Distance = 0.f;

	UPROPERTY(EditAnywhere, Category = "Input", meta = (Units = "deg"))
	float SignedAngle = 0.f;

	UPROPERTY(VisibleAnywhere, Category = "Output")
	FName PatternName;

	UPROPERTY(VisibleAnywhere, Category = "Output")
	TObjectPtr<const UBFBossAttackDefinition> Attack;
};

// Rolls one pattern of the set with the pattern rules and puts it on the outputs. Fails when no pattern can start.
USTRUCT(meta = (DisplayName = "Select Pattern", Category = "Boss"))
struct FBFStateTreeTask_SelectPattern : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFStateTreeSelectPatternInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct FBFStateTreeActivateAttackInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<ABFBossCharacter> Boss;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<const UBFBossAttackDefinition> Attack;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<AActor> Target;
};

// Starts the boss attack ability for the attack and runs until the ability ends. Fails when the ability does not start.
USTRUCT(meta = (DisplayName = "Activate Attack", Category = "Boss"))
struct FBFStateTreeTask_ActivateAttack : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFStateTreeActivateAttackInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct FBFStateTreeApproachTargetInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<ABFBossCharacter> Boss;

	UPROPERTY(EditAnywhere, Category = "Input", meta = (Units = "cm"))
	float StopDistance = 0.f;

	// How far the walk-stop clip still carries the boss. The walk ends this much before StopDistance.
	UPROPERTY(EditAnywhere, Category = "Input", meta = (Units = "cm"))
	float StopTravel = 0.f;
};

// Walks toward the target. Succeeds when the boss stops at the stop distance or the walk hands over to a turn.
USTRUCT(meta = (DisplayName = "Approach Target", Category = "Boss"))
struct FBFStateTreeTask_ApproachTarget : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFStateTreeApproachTargetInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct FBFStateTreeBossContextInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<ABFBossCharacter> Boss;
};

// Turns in place toward the target. Succeeds when the turn clip ends with the target in front.
USTRUCT(meta = (DisplayName = "Turn To Target", Category = "Boss"))
struct FBFStateTreeTask_TurnToTarget : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFStateTreeBossContextInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};

USTRUCT()
struct FBFStateTreeRecoverInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<ABFBossCharacter> Boss;

	UPROPERTY(VisibleAnywhere, Category = "Output", meta = (Units = "s"))
	float RemainingSeconds = 0.f;
};

// Stands for a Recovery time rolled from the combat settings, then clears State.Boss.Recovering.
USTRUCT(meta = (DisplayName = "Recover", Category = "Boss"))
struct FBFStateTreeTask_Recover : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFStateTreeRecoverInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
