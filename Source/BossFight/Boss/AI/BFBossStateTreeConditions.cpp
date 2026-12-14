#include "Boss/AI/BFBossStateTreeConditions.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Boss/AI/BFBossConditionRules.h"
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
