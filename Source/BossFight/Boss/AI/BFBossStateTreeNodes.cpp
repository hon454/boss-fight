#include "Boss/AI/BFBossStateTreeNodes.h"

#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossCombatSettings.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "Boss/BFBossLocomotionSettings.h"
#include "BossFight.h"
#include "StateTreeLinker.h"

bool FBFBossStateTreeTaskBase::Link(FStateTreeLinker& Linker)
{
	Linker.LinkExternalData(CombatHandle);
	return true;
}

namespace
{
	EStateTreeRunStatus ToRunStatus(EBFBossStepResult Result)
	{
		switch (Result)
		{
		case EBFBossStepResult::Done:
			return EStateTreeRunStatus::Succeeded;
		case EBFBossStepResult::Failed:
			return EStateTreeRunStatus::Failed;
		default:
			return EStateTreeRunStatus::Running;
		}
	}
}

EStateTreeRunStatus FBFStateTreeTask_BossApproach::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	return ToRunStatus(Context.GetExternalData(CombatHandle).StepApproach());
}

void FBFStateTreeTask_BossApproach::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	if (UBFBossLocomotionComponent* Locomotion = Context.GetExternalData(CombatHandle).GetLocomotion())
	{
		Locomotion->StopMoving();
	}
}

EStateTreeRunStatus FBFStateTreeTask_BossTurn::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	return ToRunStatus(Context.GetExternalData(CombatHandle).StepTurn());
}

EStateTreeRunStatus FBFStateTreeTask_BossAttack::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	UBFBossCombatComponent& Combat = Context.GetExternalData(CombatHandle);
	return Combat.TryStartChosenAttack(Combat.GetTarget()) ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FBFStateTreeTask_BossAttack::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	UBFBossCombatComponent& Combat = Context.GetExternalData(CombatHandle);
	if (Combat.IsAttacking())
	{
		return EStateTreeRunStatus::Running;
	}
	// StateTree picks the next state before ExitState runs, so the cooldown and recovery flag must be set here.
	Combat.NotifyAttackEnded();
	return EStateTreeRunStatus::Succeeded;
}

void FBFStateTreeTask_BossAttack::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	Context.GetExternalData(CombatHandle).NotifyAttackEnded();
}

EStateTreeRunStatus FBFStateTreeTask_BossRecover::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	Context.GetInstanceData(*this).RemainingSeconds = Context.GetExternalData(CombatHandle).BeginRecovery();
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FBFStateTreeTask_BossRecover::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	InstanceData.RemainingSeconds -= DeltaTime;
	if (InstanceData.RemainingSeconds > 0.f)
	{
		return EStateTreeRunStatus::Running;
	}
	// Cleared before completing so the next selection does not pick Recover again.
	Context.GetExternalData(CombatHandle).FinishRecovery();
	return EStateTreeRunStatus::Succeeded;
}

void FBFStateTreeTask_BossRecover::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	Context.GetExternalData(CombatHandle).FinishRecovery();
}

EStateTreeRunStatus FBFStateTreeTask_BossWait::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	const UBFBossCombatComponent& Combat = Context.GetExternalData(CombatHandle);
	Context.GetInstanceData(*this).RemainingSeconds = Combat.GetSettings() ? Combat.GetSettings()->ReselectSeconds : 0.f;
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FBFStateTreeTask_BossWait::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	InstanceData.RemainingSeconds -= DeltaTime;
	return InstanceData.RemainingSeconds > 0.f ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Succeeded;
}

bool FBFStateTreeCondition_Boss::Link(FStateTreeLinker& Linker)
{
	Linker.LinkExternalData(CombatHandle);
	return true;
}

bool FBFStateTreeCondition_Boss::TestCondition(FStateTreeExecutionContext& Context) const
{
	const UBFBossCombatComponent& Combat = Context.GetExternalData(CombatHandle);
	bool bResult = false;
	switch (Check)
	{
	case EBFBossCondition::NeedsRecovery:
		bResult = Combat.NeedsRecovery();
		break;
	case EBFBossCondition::HasEligiblePattern:
		bResult = Combat.HasEligiblePattern();
		break;
	case EBFBossCondition::NeedsTurn:
		bResult = Combat.NeedsTurn();
		break;
	case EBFBossCondition::NeedsApproach:
		bResult = Combat.NeedsApproach();
		break;
	case EBFBossCondition::Dead:
		bResult = Combat.IsDead();
		break;
	}
	return bResult != bInvert;
}
