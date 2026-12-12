#include "Boss/AI/BFBossStateTreeConditions.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Boss/AI/BFBossConditionRules.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossPatternRules.h"
#include "Boss/BFBossPatternSet.h"
#include "Character/BFBossCharacter.h"
#include "StateTreeNodeBase.h"

bool FBFStateTreeCondition_AbsoluteAngleCompare::TestCondition(FStateTreeExecutionContext& Context) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	const bool bResult = BFBossConditionRules::CompareAbsoluteAngle(InstanceData.SignedAngle, Operator, InstanceData.Threshold);
	SET_NODE_CUSTOM_TRACE_TEXT(Context, Override, TEXT("%s|%.2f| vs %.2f"), bInvert ? TEXT("not ") : TEXT(""), InstanceData.SignedAngle, InstanceData.Threshold);
	return bResult != bInvert;
}

bool FBFStateTreeCondition_HasEligiblePattern::TestCondition(FStateTreeExecutionContext& Context) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	const UBFBossCombatComponent* Combat = InstanceData.Boss ? InstanceData.Boss->GetCombat() : nullptr;
	const bool bResult = Combat && !Combat->IsDead() && InstanceData.PatternSet && InstanceData.Target
		&& BFBossPatternRules::HasEligiblePattern(Combat->MakePatternRules(*InstanceData.PatternSet, InstanceData.Target),
			Combat->MakePatternContext(*InstanceData.PatternSet, InstanceData.Distance, InstanceData.SignedAngle));
	SET_NODE_CUSTOM_TRACE_TEXT(Context, Override, TEXT("%s%s distance=%.1f angle=%.2f"), bInvert ? TEXT("not ") : TEXT(""), *GetNameSafe(InstanceData.PatternSet), InstanceData.Distance, InstanceData.SignedAngle);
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
