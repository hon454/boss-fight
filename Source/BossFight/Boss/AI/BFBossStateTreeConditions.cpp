#include "Boss/AI/BFBossStateTreeConditions.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Arena/BFArenaBoundary.h"
#include "Boss/AI/BFBossConditionRules.h"
#include "BossFight.h"
#include "Engine/World.h"
#include "StateTreeNodeBase.h"

bool FBFStateTreeCondition_AbsoluteAngleCompare::TestCondition(FStateTreeExecutionContext& Context) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	const bool bResult = BFBossConditionRules::CompareAbsoluteAngle(InstanceData.SignedAngle, Operator, InstanceData.Threshold);
	SET_NODE_CUSTOM_TRACE_TEXT(Context, Override, TEXT("%s|%.2f| vs %.2f"), bInvert ? TEXT("not ") : TEXT(""), InstanceData.SignedAngle, InstanceData.Threshold);
	return bResult != bInvert;
}

bool FBFStateTreeCondition_HasOwnedTag::TestCondition(FStateTreeExecutionContext& Context) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(InstanceData.Actor);
	const bool bResult = ASC && ASC->HasMatchingGameplayTag(InstanceData.Tag);
	SET_NODE_CUSTOM_TRACE_TEXT(Context, Override, TEXT("%s%s"), bInvert ? TEXT("not ") : TEXT(""), *InstanceData.Tag.ToString());
	return bResult != bInvert;
}

bool FBFStateTreeCondition_CanReachInArena::TestCondition(FStateTreeExecutionContext& Context) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	const AActor* Actor = InstanceData.Actor;
	SET_NODE_CUSTOM_TRACE_TEXT(Context, Override, TEXT("%s%.0f cm at %.0f degrees"), bInvert ? TEXT("not ") : TEXT(""), InstanceData.Distance, InstanceData.Direction);
	if (!Actor)
	{
		return false;
	}
	const FVector Start = Actor->GetActorLocation();
	const FVector Direction = BFBossConditionRules::GetDirectionFromFacing(Actor->GetActorRotation(), InstanceData.Direction);
	const bool bReaches = ABFArenaBoundary::CanReach(Actor->GetWorld(), Start, Direction, InstanceData.Distance);
	UE_CLOG(!bReaches && !bInvert, LogBossFight, Log, TEXT("BFBossMove blocked boss=%s direction=%.0f distance=%.0f start=%s frame=%llu time=%.4f"), *GetNameSafe(Actor), InstanceData.Direction, InstanceData.Distance,
		*Start.ToCompactString(), GFrameCounter, Actor->GetWorld()->GetTimeSeconds());
	return bReaches != bInvert;
}
