#include "Boss/AI/BFBossStateTreeTasks.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/BFBossAttackAbility.h"
#include "AbilitySystem/BFTagCooldownEffect.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossCombatSettings.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "Boss/BFBossLocomotionSettings.h"
#include "BossFight.h"
#include "Character/BFBossCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "StateTreeAsyncExecutionContext.h"

namespace
{
	UBFBossCombatComponent* GetCombat(const ABFBossCharacter* Boss)
	{
		return Boss ? Boss->GetCombat() : nullptr;
	}

	UAnimInstance* GetAnimInstance(const ABFBossCharacter* Boss)
	{
		return Boss && Boss->GetMesh() ? Boss->GetMesh()->GetAnimInstance() : nullptr;
	}

	EStateTreeRunStatus UpdateTurn(FBFStateTreeTurnToTargetInstanceData& InstanceData)
	{
		const UBFBossCombatComponent* Combat = GetCombat(InstanceData.Boss);
		UBFBossLocomotionComponent* Locomotion = InstanceData.Boss ? InstanceData.Boss->GetLocomotion() : nullptr;
		if (!Combat || !Locomotion)
		{
			return EStateTreeRunStatus::Failed;
		}
		if (InstanceData.bStarted)
		{
			return Locomotion->IsTurning() ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Succeeded;
		}
		const AActor* Target = Combat->GetTarget();
		InstanceData.bStarted = Locomotion->TurnToward(Target) == EBFBossMoveResult::Turning;
		return Target ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Failed;
	}

	// Without a target the target is endlessly far: no pattern's distance range holds it.
	constexpr float NoTargetDistance = TNumericLimits<float>::Max();

	void UpdateTargetInfo(FBFStateTreeBossTargetInfoInstanceData& InstanceData, float DeltaTime)
	{
		const ABFBossCharacter* Boss = InstanceData.Boss;
		const UBFBossCombatComponent* Combat = GetCombat(Boss);
		const UBFBossLocomotionComponent* Locomotion = Boss ? Boss->GetLocomotion() : nullptr;
		InstanceData.Target = Combat ? Combat->GetTarget() : nullptr;
		InstanceData.bHasTarget = Locomotion && InstanceData.Target;
		InstanceData.Distance = InstanceData.bHasTarget ? Locomotion->GetDistanceTo(InstanceData.Target) : NoTargetDistance;
		InstanceData.SignedAngle = InstanceData.bHasTarget ? Locomotion->GetSignedYawTo(InstanceData.Target) : 0.f;
		InstanceData.Combat = Combat ? Combat->GetSettings() : nullptr;
		InstanceData.Locomotion = Locomotion ? Locomotion->GetSettings() : nullptr;
		for (int32 Index = 0; Index < InstanceData.DwellSeconds.Num(); ++Index)
		{
			float& Seconds = InstanceData.DwellSeconds[Index];
			Seconds = InstanceData.Distance <= InstanceData.DwellDistances[Index] ? Seconds + DeltaTime : 0.f;
		}
	}
}

FBFStateTreeTask_BossTargetInfo::FBFStateTreeTask_BossTargetInfo()
{
	bShouldCallTick = true;
}

EStateTreeRunStatus FBFStateTreeTask_BossTargetInfo::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	InstanceData.DwellSeconds.Init(0.f, InstanceData.DwellDistances.Num());
	UpdateTargetInfo(InstanceData, 0.f);
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FBFStateTreeTask_BossTargetInfo::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	UpdateTargetInfo(Context.GetInstanceData(*this), DeltaTime);
	return EStateTreeRunStatus::Running;
}

FBFStateTreeTask_ActivateAttack::FBFStateTreeTask_ActivateAttack()
{
	bShouldCallTick = false;
}

EStateTreeRunStatus FBFStateTreeTask_ActivateAttack::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	UBFBossCombatComponent* Combat = GetCombat(InstanceData.Boss);
	UAbilitySystemComponent* ASC = InstanceData.Boss ? InstanceData.Boss->GetAbilitySystemComponent() : nullptr;
	// An ability that ended inside its own activation has already sent its end callback.
	if (!Combat || !ASC || !Combat->StartAttack(InstanceData.Target, InstanceData.Attack) || !Combat->IsAttacking())
	{
		return EStateTreeRunStatus::Failed;
	}
	InstanceData.AbilityEndedHandle = ASC->OnAbilityEnded.AddLambda([WeakContext = Context.MakeWeakExecutionContext()](const FAbilityEndedData& Data)
	{
		if (Data.AbilityThatEnded && Data.AbilityThatEnded->IsA<UBFBossAttackAbility>())
		{
			WeakContext.FinishTask(Data.bWasCancelled ? EStateTreeFinishTaskType::Failed : EStateTreeFinishTaskType::Succeeded);
		}
	});
	return EStateTreeRunStatus::Running;
}

void FBFStateTreeTask_ActivateAttack::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	const UBFBossCombatComponent* Combat = GetCombat(InstanceData.Boss);
	UAbilitySystemComponent* ASC = InstanceData.Boss ? InstanceData.Boss->GetAbilitySystemComponent() : nullptr;
	if (!Combat || !ASC || !InstanceData.AbilityEndedHandle.IsValid())
	{
		return;
	}
	ASC->OnAbilityEnded.Remove(InstanceData.AbilityEndedHandle);
	InstanceData.AbilityEndedHandle.Reset();
	if (Combat->IsAttacking())
	{
		ASC->CancelAbility(GetMutableDefault<UBFBossAttackAbility>());
	}
}

FBFStateTreeTask_SetTagCooldown::FBFStateTreeTask_SetTagCooldown()
{
	bShouldCallTick = false;
#if WITH_EDITORONLY_DATA
	bConsideredForCompletion = false;
	bCanEditConsideredForCompletion = false;
#endif
}

void FBFStateTreeTask_SetTagCooldown::StateCompleted(FStateTreeExecutionContext& Context, const EStateTreeRunStatus CompletionStatus, const FStateTreeActiveStates& CompletedActiveStates) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(InstanceData.Actor))
	{
		UBFTagCooldownEffect::Apply(*ASC, InstanceData.Tag, InstanceData.Seconds);
	}
}

FBFStateTreeTask_GrantTag::FBFStateTreeTask_GrantTag()
{
	bShouldCallTick = false;
#if WITH_EDITORONLY_DATA
	bConsideredForCompletion = false;
	bCanEditConsideredForCompletion = false;
#endif
}

EStateTreeRunStatus FBFStateTreeTask_GrantTag::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(InstanceData.Actor))
	{
		ASC->AddLooseGameplayTag(InstanceData.Tag);
	}
	return EStateTreeRunStatus::Running;
}

void FBFStateTreeTask_GrantTag::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(InstanceData.Actor))
	{
		ASC->RemoveLooseGameplayTag(InstanceData.Tag);
	}
}

EStateTreeRunStatus FBFStateTreeTask_ApproachTarget::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	const UBFBossCombatComponent* Combat = GetCombat(InstanceData.Boss);
	UBFBossLocomotionComponent* Locomotion = InstanceData.Boss ? InstanceData.Boss->GetLocomotion() : nullptr;
	const AActor* Target = Combat ? Combat->GetTarget() : nullptr;
	if (!Locomotion || !Target)
	{
		return EStateTreeRunStatus::Failed;
	}
	return Locomotion->MoveToward(Target, InstanceData.StopDistance) == EBFBossMoveResult::Arrived ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Running;
}

void FBFStateTreeTask_ApproachTarget::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	const ABFBossCharacter* Boss = Context.GetInstanceData(*this).Boss;
	if (UBFBossLocomotionComponent* Locomotion = Boss ? Boss->GetLocomotion() : nullptr)
	{
		Locomotion->StopMoving();
	}
}

EStateTreeRunStatus FBFStateTreeTask_TurnToTarget::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	InstanceData.bStarted = false;
	return UpdateTurn(InstanceData);
}

EStateTreeRunStatus FBFStateTreeTask_TurnToTarget::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	return UpdateTurn(Context.GetInstanceData(*this));
}

EStateTreeRunStatus FBFStateTreeTask_PlayMontage::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	UAnimInstance* AnimInstance = GetAnimInstance(InstanceData.Boss);
	UAnimMontage* Montage = InstanceData.Montage;
	if (!AnimInstance || !Montage || AnimInstance->Montage_Play(Montage) <= 0.f)
	{
		return EStateTreeRunStatus::Failed;
	}
	if (InstanceData.bLoop)
	{
		const FName Section = Montage->GetSectionName(0);
		AnimInstance->Montage_SetNextSection(Section, Section, Montage);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFBoss montage begin montage=%s loop=%d length=%.3f frame=%llu"), *Montage->GetName(), InstanceData.bLoop ? 1 : 0, Montage->GetPlayLength(), GFrameCounter);
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FBFStateTreeTask_PlayMontage::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	const UAnimInstance* AnimInstance = GetAnimInstance(InstanceData.Boss);
	// A montage without auto blend out sends no end callback when it stops on its last pose, so the task asks every tick.
	if (AnimInstance && AnimInstance->Montage_IsPlaying(InstanceData.Montage))
	{
		return EStateTreeRunStatus::Running;
	}
	UE_LOG(LogBossFight, Log, TEXT("BFBoss montage end montage=%s frame=%llu"), *GetNameSafe(InstanceData.Montage), GFrameCounter);
	return EStateTreeRunStatus::Succeeded;
}

void FBFStateTreeTask_PlayMontage::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	UAnimInstance* AnimInstance = GetAnimInstance(InstanceData.Boss);
	UAnimMontage* Montage = InstanceData.Montage;
	if (AnimInstance && Montage && AnimInstance->Montage_IsActive(Montage))
	{
		AnimInstance->Montage_Stop(Montage->BlendOut.GetBlendTime(), Montage);
	}
}
