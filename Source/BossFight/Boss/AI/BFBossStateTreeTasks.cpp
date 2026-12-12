#include "Boss/AI/BFBossStateTreeTasks.h"

#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossCombatSettings.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "Boss/BFBossLocomotionSettings.h"
#include "Boss/BFBossPatternSet.h"
#include "Character/BFBossCharacter.h"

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

	UBFBossCombatComponent* GetCombat(const ABFBossCharacter* Boss)
	{
		return Boss ? Boss->GetCombat() : nullptr;
	}

	void UpdateTargetInfo(FBFStateTreeBossTargetInfoInstanceData& InstanceData)
	{
		const ABFBossCharacter* Boss = InstanceData.Boss;
		const UBFBossCombatComponent* Combat = GetCombat(Boss);
		const UBFBossLocomotionComponent* Locomotion = Boss ? Boss->GetLocomotion() : nullptr;
		InstanceData.Target = Combat ? Combat->GetTarget() : nullptr;
		InstanceData.Distance = Locomotion && InstanceData.Target ? Locomotion->GetDistanceTo(InstanceData.Target) : 0.f;
		InstanceData.SignedAngle = Locomotion && InstanceData.Target ? Locomotion->GetSignedYawTo(InstanceData.Target) : 0.f;
		InstanceData.Combat = Combat ? Combat->GetSettings() : nullptr;
		InstanceData.Locomotion = Locomotion ? Locomotion->GetSettings() : nullptr;
	}
}

FBFStateTreeTask_BossTargetInfo::FBFStateTreeTask_BossTargetInfo()
{
	bShouldCallTick = true;
}

EStateTreeRunStatus FBFStateTreeTask_BossTargetInfo::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	UpdateTargetInfo(Context.GetInstanceData(*this));
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FBFStateTreeTask_BossTargetInfo::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	UpdateTargetInfo(Context.GetInstanceData(*this));
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FBFStateTreeTask_SelectPattern::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	UBFBossCombatComponent* Combat = GetCombat(InstanceData.Boss);
	const FBFBossPattern* Pattern = Combat && InstanceData.PatternSet ? Combat->ChoosePattern(*InstanceData.PatternSet, InstanceData.Target, InstanceData.Distance, InstanceData.SignedAngle) : nullptr;
	InstanceData.PatternName = Pattern ? Pattern->Name : NAME_None;
	InstanceData.Attack = Pattern ? Pattern->Attack.Get() : nullptr;
	return Pattern ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FBFStateTreeTask_ActivateAttack::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	UBFBossCombatComponent* Combat = GetCombat(InstanceData.Boss);
	return Combat && Combat->StartAttack(InstanceData.Target, InstanceData.Attack) ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FBFStateTreeTask_ActivateAttack::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	UBFBossCombatComponent* Combat = GetCombat(Context.GetInstanceData(*this).Boss);
	if (!Combat)
	{
		return EStateTreeRunStatus::Failed;
	}
	if (Combat->IsAttacking())
	{
		return EStateTreeRunStatus::Running;
	}
	Combat->NotifyAttackEnded();
	return EStateTreeRunStatus::Succeeded;
}

void FBFStateTreeTask_ActivateAttack::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	if (UBFBossCombatComponent* Combat = GetCombat(Context.GetInstanceData(*this).Boss))
	{
		Combat->NotifyAttackEnded();
	}
}

EStateTreeRunStatus FBFStateTreeTask_ApproachTarget::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	UBFBossCombatComponent* Combat = GetCombat(InstanceData.Boss);
	return Combat ? ToRunStatus(Combat->StepApproach(InstanceData.StopDistance + InstanceData.StopTravel)) : EStateTreeRunStatus::Failed;
}

void FBFStateTreeTask_ApproachTarget::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	const ABFBossCharacter* Boss = Context.GetInstanceData(*this).Boss;
	if (UBFBossLocomotionComponent* Locomotion = Boss ? Boss->GetLocomotion() : nullptr)
	{
		Locomotion->StopMoving();
	}
}

EStateTreeRunStatus FBFStateTreeTask_TurnToTarget::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	UBFBossCombatComponent* Combat = GetCombat(Context.GetInstanceData(*this).Boss);
	return Combat ? ToRunStatus(Combat->StepTurn()) : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FBFStateTreeTask_Recover::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	UBFBossCombatComponent* Combat = GetCombat(InstanceData.Boss);
	if (!Combat)
	{
		return EStateTreeRunStatus::Failed;
	}
	InstanceData.RemainingSeconds = Combat->BeginRecovery();
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FBFStateTreeTask_Recover::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	InstanceData.RemainingSeconds -= DeltaTime;
	if (InstanceData.RemainingSeconds > 0.f)
	{
		return EStateTreeRunStatus::Running;
	}
	// Cleared before completing: the next selection runs before ExitState and must not pick Recover again.
	if (UBFBossCombatComponent* Combat = GetCombat(InstanceData.Boss))
	{
		Combat->FinishRecovery();
	}
	return EStateTreeRunStatus::Succeeded;
}

void FBFStateTreeTask_Recover::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	if (UBFBossCombatComponent* Combat = GetCombat(Context.GetInstanceData(*this).Boss))
	{
		Combat->FinishRecovery();
	}
}
