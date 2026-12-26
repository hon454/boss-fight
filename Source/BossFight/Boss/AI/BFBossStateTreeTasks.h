#pragma once

#include "GameplayTagContainer.h"
#include "StateTreeExecutionContext.h"
#include "StateTreeTaskBase.h"
#include "BFBossStateTreeTasks.generated.h"

class ABFBossCharacter;
class UAnimMontage;
class UBFBossAttackDefinition;
class UBFBossCombatSettings;
class UBFBossLocomotionSettings;

USTRUCT()
struct FBFStateTreeBossTargetInfoInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<ABFBossCharacter> Boss;

	// The distances (cm) whose dwell the tree reads.
	UPROPERTY(EditAnywhere, Category = "Parameter")
	TArray<float> DwellDistances;

	UPROPERTY(VisibleAnywhere, Category = "Output")
	TObjectPtr<AActor> Target;

	UPROPERTY(VisibleAnywhere, Category = "Output")
	bool bHasTarget = false;

	UPROPERTY(VisibleAnywhere, Category = "Output", meta = (Units = "cm"))
	float Distance = 0.f;

	// Negative on the boss's left, positive on its right.
	UPROPERTY(VisibleAnywhere, Category = "Output", meta = (Units = "deg"))
	float SignedAngle = 0.f;

	UPROPERTY(VisibleAnywhere, Category = "Output")
	TObjectPtr<const UBFBossCombatSettings> Combat;

	UPROPERTY(VisibleAnywhere, Category = "Output")
	TObjectPtr<const UBFBossLocomotionSettings> Locomotion;

	// How long the target has stayed within each of DwellDistances, in their order. Leaving the distance starts the count again from 0.
	UPROPERTY(VisibleAnywhere, Category = "Output")
	TArray<float> DwellSeconds;

	// How long the boss itself has stayed in one place: within RelocateRadius of its combat settings.
	UPROPERTY(VisibleAnywhere, Category = "Output", meta = (Units = "s"))
	float StaySeconds = 0.f;

	FVector StayPlace = FVector::ZeroVector;
};

// Global task: the boss's target, its distance, signed angle and dwell, the boss's own stay, and the boss's two settings assets, every tick.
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
struct FBFStateTreeActivateAttackInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<ABFBossCharacter> Boss;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	TObjectPtr<const UBFBossAttackDefinition> Attack;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<AActor> Target;

	FDelegateHandle AbilityEndedHandle;
};

// Starts the boss attack ability for the attack and finishes when the ability ends. Fails when the ability does not start or is cancelled.
USTRUCT(meta = (DisplayName = "Activate Attack", Category = "Boss"))
struct FBFStateTreeTask_ActivateAttack : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFStateTreeActivateAttackInstanceData;

	FBFStateTreeTask_ActivateAttack();

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct FBFStateTreeSetTagCooldownInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<ABFBossCharacter> Actor;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Categories = "Cooldown"))
	FGameplayTag Tag;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = 0.0, Units = "s"))
	float Seconds = 0.f;
};

// Puts the tag on the actor for a time, counted from when the state completes. It never completes the state. The tag is on before
// the next state is selected. A state that a transition leaves before it completes sets no cooldown. 0 seconds takes the tag off.
USTRUCT(meta = (DisplayName = "Set Tag Cooldown", Category = "Boss"))
struct FBFStateTreeTask_SetTagCooldown : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFStateTreeSetTagCooldownInstanceData;

	FBFStateTreeTask_SetTagCooldown();

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual void StateCompleted(FStateTreeExecutionContext& Context, const EStateTreeRunStatus CompletionStatus, const FStateTreeActiveStates& CompletedActiveStates) const override;
};

USTRUCT()
struct FBFStateTreeGrantTagInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AActor> Actor;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Categories = "State"))
	FGameplayTag Tag;
};

// Keeps the tag on the actor while the state is active, so that code reads the tag and not the state's name. It never completes the
// state. As the state's first task the tag is on before the other tasks start and goes after they have ended.
USTRUCT(meta = (DisplayName = "Grant Tag", Category = "Boss"))
struct FBFStateTreeTask_GrantTag : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFStateTreeGrantTagInstanceData;

	FBFStateTreeTask_GrantTag();

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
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
};

// Walks toward the target. Succeeds when the boss stops at the stop distance. Fails without a target.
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
struct FBFStateTreeTurnToTargetInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<ABFBossCharacter> Boss;

	bool bStarted = false;
};

// Turns in place toward the target once and succeeds when the turn ends, wherever the target is by then. Fails without a target.
USTRUCT(meta = (DisplayName = "Turn To Target", Category = "Boss"))
struct FBFStateTreeTask_TurnToTarget : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFStateTreeTurnToTargetInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};

USTRUCT()
struct FBFStateTreeTurnToPlaceInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<ABFBossCharacter> Boss;

	UPROPERTY(EditAnywhere, Category = "Input")
	FVector Place = FVector::ZeroVector;

	bool bStarted = false;
};

// Turns in place toward the place once and succeeds when the turn ends.
USTRUCT(meta = (DisplayName = "Turn To Place", Category = "Boss"))
struct FBFStateTreeTask_TurnToPlace : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFStateTreeTurnToPlaceInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};

USTRUCT()
struct FBFStateTreePickOpenPlaceInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<ABFBossCharacter> Boss;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<AActor> Target;

	UPROPERTY(EditAnywhere, Category = "Input", meta = (Units = "cm"))
	float Distance = 0.f;

	UPROPERTY(EditAnywhere, Category = "Input", meta = (Units = "cm"))
	float HeadReach = 0.f;

	UPROPERTY(EditAnywhere, Category = "Input", meta = (Units = "cm"))
	float SideDistance = 0.f;

	UPROPERTY(EditAnywhere, Category = "Input", meta = (Units = "deg"))
	float MaxAngle = 0.f;

	UPROPERTY(EditAnywhere, Category = "Input", meta = (Units = "deg"))
	float WideMaxAngle = 0.f;

	UPROPERTY(VisibleAnywhere, Category = "Output")
	FVector Place = FVector::ZeroVector;

	// Of the place, from where the boss faced when it picked. Negative is left.
	UPROPERTY(VisibleAnywhere, Category = "Output", meta = (Units = "deg"))
	float SignedAngle = 0.f;
};

// Picks once a place this far away that has room in the arena and whose way passes the target at a side
// (BFArenaBoundaryRules::FindWalkDirection). It never completes the state. Put it on the parent of the states that go there.
USTRUCT(meta = (DisplayName = "Pick Open Place", Category = "Boss"))
struct FBFStateTreeTask_PickOpenPlace : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFStateTreePickOpenPlaceInstanceData;

	FBFStateTreeTask_PickOpenPlace();

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct FBFStateTreeWalkToPlaceInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<ABFBossCharacter> Boss;

	UPROPERTY(EditAnywhere, Category = "Input")
	FVector Place = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Input", meta = (Units = "s"))
	float MaxWalkSeconds = 0.f;

	float WalkSeconds = 0.f;
};

// Walks to the place. Succeeds when the boss is level with it, or where the boss is after MaxWalkSeconds of walking.
USTRUCT(meta = (DisplayName = "Walk To Place", Category = "Boss"))
struct FBFStateTreeTask_WalkToPlace : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFStateTreeWalkToPlaceInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct FBFStateTreePlayMontageInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<ABFBossCharacter> Boss;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	TObjectPtr<UAnimMontage> Montage;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bLoop = false;
};

// Plays the montage on the boss and succeeds when it ends. With bLoop its first section repeats until the state is left.
// Fails when the montage does not start. Leaving the state stops the montage.
USTRUCT(meta = (DisplayName = "Play Montage", Category = "Boss"))
struct FBFStateTreeTask_PlayMontage : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFStateTreePlayMontageInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
