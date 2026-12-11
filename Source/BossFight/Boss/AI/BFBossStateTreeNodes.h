#pragma once

#include "StateTreeConditionBase.h"
#include "StateTreeExecutionContext.h"
#include "StateTreeTaskBase.h"
#include "BFBossStateTreeNodes.generated.h"

class UBFBossCombatComponent;

USTRUCT()
struct FBFBossStateTreeTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "Boss")
	float RemainingSeconds = 0.f;
};

USTRUCT(meta = (Hidden))
struct FBFBossStateTreeTaskBase : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFBossStateTreeTaskInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool Link(FStateTreeLinker& Linker) override;

protected:
	TStateTreeExternalDataHandle<UBFBossCombatComponent> CombatHandle;
};

USTRUCT(meta = (DisplayName = "Boss Approach", Category = "Boss"))
struct FBFStateTreeTask_BossApproach : public FBFBossStateTreeTaskBase
{
	GENERATED_BODY()

	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT(meta = (DisplayName = "Boss Turn", Category = "Boss"))
struct FBFStateTreeTask_BossTurn : public FBFBossStateTreeTaskBase
{
	GENERATED_BODY()

	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};

USTRUCT(meta = (DisplayName = "Boss Attack", Category = "Boss"))
struct FBFStateTreeTask_BossAttack : public FBFBossStateTreeTaskBase
{
	GENERATED_BODY()

	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT(meta = (DisplayName = "Boss Recover", Category = "Boss"))
struct FBFStateTreeTask_BossRecover : public FBFBossStateTreeTaskBase
{
	GENERATED_BODY()

	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT(meta = (DisplayName = "Boss Wait", Category = "Boss"))
struct FBFStateTreeTask_BossWait : public FBFBossStateTreeTaskBase
{
	GENERATED_BODY()

	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};

USTRUCT()
struct FBFBossStateTreeConditionInstanceData
{
	GENERATED_BODY()
};

UENUM()
enum class EBFBossCondition : uint8
{
	NeedsRecovery,
	HasEligiblePattern,
	NeedsTurn,
	NeedsApproach,
	Dead
};

USTRUCT(meta = (DisplayName = "Boss Check", Category = "Boss"))
struct FBFStateTreeCondition_Boss : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFBossStateTreeConditionInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool Link(FStateTreeLinker& Linker) override;
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	EBFBossCondition Check = EBFBossCondition::NeedsRecovery;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bInvert = false;

private:
	TStateTreeExternalDataHandle<UBFBossCombatComponent> CombatHandle;
};
