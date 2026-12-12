#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Boss/AI/BFBossConditionRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossConditionRulesTest, "BossFight.Dragon.StateTree.ConditionRules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossConditionRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFBossConditionRules;
	using UE::StateTree::EComparisonOperator;

	TestTrue(TEXT("45 degrees on the right reaches a 45-degree threshold"), CompareAbsoluteAngle(45.f, EComparisonOperator::GreaterOrEqual, 45.f));
	TestTrue(TEXT("45 degrees on the left reaches a 45-degree threshold"), CompareAbsoluteAngle(-45.f, EComparisonOperator::GreaterOrEqual, 45.f));
	TestFalse(TEXT("44.9 degrees on the left stays under a 45-degree threshold"), CompareAbsoluteAngle(-44.9f, EComparisonOperator::GreaterOrEqual, 45.f));
	TestTrue(TEXT("Straight behind on the left reaches the threshold"), CompareAbsoluteAngle(-180.f, EComparisonOperator::GreaterOrEqual, 45.f));
	TestFalse(TEXT("Exactly at the threshold is not greater"), CompareAbsoluteAngle(45.f, EComparisonOperator::Greater, 45.f));
	TestTrue(TEXT("Straight ahead is less than the threshold"), CompareAbsoluteAngle(0.f, EComparisonOperator::Less, 45.f));
	TestTrue(TEXT("Left and right compare the same with LessOrEqual"), CompareAbsoluteAngle(-30.f, EComparisonOperator::LessOrEqual, 30.f) && CompareAbsoluteAngle(30.f, EComparisonOperator::LessOrEqual, 30.f));
	TestTrue(TEXT("Equal ignores the side"), CompareAbsoluteAngle(-90.f, EComparisonOperator::Equal, 90.f));
	TestFalse(TEXT("NotEqual ignores the side"), CompareAbsoluteAngle(-90.f, EComparisonOperator::NotEqual, 90.f));

	return true;
}

#endif
