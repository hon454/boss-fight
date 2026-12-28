#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Boss/AI/BFBossStateTreeConditions.h"
#include "Conditions/StateTreeCommonConditions.h"
#include "StateTree.h"

namespace BFTestStateTree
{
	inline const FCompactStateTreeState* FindState(const UStateTree& Tree, FName Name, FName Parent = NAME_None)
	{
		return Tree.GetStates().FindByPredicate([&Tree, Name, Parent](const FCompactStateTreeState& State)
		{
			const FCompactStateTreeState* ParentState = Tree.GetStateFromHandle(State.Parent);
			return State.Name == Name && (Parent.IsNone() || (ParentState && ParentState->Name == Parent));
		});
	}

	struct FBFTestEnterCondition
	{
		FConstStructView Node;
		FConstStructView Values;
	};

	inline FBFTestEnterCondition GetEnterCondition(const UStateTree& Tree, const FCompactStateTreeState& State, int32 Index)
	{
		const FConstStructView Node = Tree.GetNode(State.EnterConditionsBegin + Index);
		return { Node, Tree.GetDefaultEvaluationScopeInstanceData().GetStruct(Node.Get<const FStateTreeNodeBase>().InstanceTemplateIndex.Get()) };
	}

	// The enter conditions of a state with their values, as text.
	inline TArray<FString> DescribeEnterConditions(const UStateTree& Tree, const FCompactStateTreeState& State)
	{
		TArray<FString> Conditions;
		for (int32 Index = 0; Index < State.EnterConditionsNum; ++Index)
		{
			const FBFTestEnterCondition Condition = GetEnterCondition(Tree, State, Index);
			FString Text = Condition.Node.GetScriptStruct()->GetName();
			for (const TCHAR* Name : { TEXT("Operator"), TEXT("bInvert") })
			{
				if (const FProperty* Property = Condition.Node.GetScriptStruct()->FindPropertyByName(Name))
				{
					Text += FString::Printf(TEXT(" %s="), Name);
					Property->ExportTextItem_InContainer(Text, Condition.Node.GetMemory(), nullptr, nullptr, PPF_None);
				}
			}
			Condition.Values.GetScriptStruct()->ExportText(Text, Condition.Values.GetMemory(), nullptr, nullptr, PPF_None, nullptr);
			Conditions.Add(MoveTemp(Text));
		}
		return Conditions;
	}

	// The engine marks the field as deprecated because its type changed. This is the new type.
	inline UE::StateTree::EComparisonOperator GetOperator(const FStateTreeCompareFloatCondition& Compare)
	{
		PRAGMA_DISABLE_DEPRECATION_WARNINGS
		return Compare.Operator;
		PRAGMA_ENABLE_DEPRECATION_WARNINGS
	}

	// Where the target stands when the tree picks an attack.
	struct FBFTestPickRange
	{
		float Nearest = 0.f;
		float Farthest = 0.f;
		float WidestAngle = 0.f;
		// Set for an attack that is not for a target straight in front.
		TOptional<float> NarrowestAngle;
		// 1 for a target on the right only, -1 for the left only, 0 for both.
		float Side = 0.f;
	};

	// Unset unless the state has exactly one nearest distance, one farthest distance and one widest angle, and at most one narrowest angle.
	inline TOptional<FBFTestPickRange> ReadPickRange(const UStateTree& Tree, const FCompactStateTreeState& State)
	{
		using UE::StateTree::EComparisonOperator;

		TArray<float> Nearest;
		TArray<float> Farthest;
		TArray<float> WidestAngle;
		TArray<float> NarrowestAngle;
		float Side = 0.f;
		for (int32 Index = 0; Index < State.EnterConditionsNum; ++Index)
		{
			const FBFTestEnterCondition Condition = GetEnterCondition(Tree, State, Index);
			if (const FStateTreeCompareFloatCondition* Compare = Condition.Node.GetPtr<const FStateTreeCompareFloatCondition>())
			{
				const EComparisonOperator Operator = GetOperator(*Compare);
				const float Limit = static_cast<float>(Condition.Values.Get<const FStateTreeCompareFloatConditionInstanceData>().Right);
				// Only the signed angle is compared with 0.
				if (Limit == 0.f && Side == 0.f && !Compare->bInvert && (Operator == EComparisonOperator::Greater || Operator == EComparisonOperator::Less))
				{
					Side = Operator == EComparisonOperator::Greater ? 1.f : -1.f;
					continue;
				}
				if (Compare->bInvert || (Operator != EComparisonOperator::GreaterOrEqual && Operator != EComparisonOperator::LessOrEqual))
				{
					return {};
				}
				(Operator == EComparisonOperator::GreaterOrEqual ? Nearest : Farthest).Add(Limit);
			}
			else if (const FBFStateTreeCondition_AbsoluteAngleCompare* Angle = Condition.Node.GetPtr<const FBFStateTreeCondition_AbsoluteAngleCompare>())
			{
				if (Angle->bInvert || (Angle->Operator != EComparisonOperator::GreaterOrEqual && Angle->Operator != EComparisonOperator::LessOrEqual))
				{
					return {};
				}
				(Angle->Operator == EComparisonOperator::GreaterOrEqual ? NarrowestAngle : WidestAngle).Add(Condition.Values.Get<const FBFStateTreeAbsoluteAngleCompareInstanceData>().Threshold);
			}
		}
		if (Nearest.Num() != 1 || Farthest.Num() != 1 || WidestAngle.Num() != 1 || NarrowestAngle.Num() > 1)
		{
			return {};
		}
		return FBFTestPickRange{ Nearest[0], Farthest[0], WidestAngle[0], NarrowestAngle.IsEmpty() ? TOptional<float>() : NarrowestAngle[0], Side };
	}
}

#endif
