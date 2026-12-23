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

	const FRotator Facing(-20.0, 90.0, 0.0);
	TestTrue(TEXT("0 degrees is where the body faces, on the level"), GetDirectionFromFacing(Facing, 0.f).Equals(FVector::RightVector, 1e-4));
	TestTrue(TEXT("180 degrees is behind the body"), GetDirectionFromFacing(Facing, 180.f).Equals(FVector::LeftVector, 1e-4));
	TestTrue(TEXT("90 degrees is to the body's right"), GetDirectionFromFacing(Facing, 90.f).Equals(FVector::BackwardVector, 1e-4));
	TestTrue(TEXT("-90 degrees is to the body's left"), GetDirectionFromFacing(Facing, -90.f).Equals(FVector::ForwardVector, 1e-4));

	return true;
}

#endif
