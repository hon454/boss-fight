#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFGameplayTags.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFDamageRules.h"
#include "Combat/BFHitReactionRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitFromAngleTest, "BossFight.HitReaction.Rules.HitFromAngle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitDirectionTest, "BossFight.HitReaction.Rules.HitDirection",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCanStartDuringHitReactionTest, "BossFight.HitReaction.Rules.CanStartDuringHitReaction",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHPChangeTest, "BossFight.HitReaction.Rules.HPChange",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitGradeRuleTest, "BossFight.HitReaction.Rules.HitGrade",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFHitReactionRulesTestData
{
	constexpr float FrontLimit = 45.f;
	constexpr float BackLimit = 135.f;
	constexpr float AngleTolerance = 0.01f;
}

bool FBFHitFromAngleTest::RunTest(const FString& Parameters)
{
	using namespace BFHitReactionRulesTestData;
	using BFHitReactionRules::GetHitFromAngle;

	TestEqual(TEXT("An attacker straight ahead is at 0"), GetHitFromAngle(FVector::ZeroVector, 0.f, FVector(200.f, 0.f, 0.f)), 0.f, AngleTolerance);
	TestEqual(TEXT("An attacker on the right (+Y) is at +90"), GetHitFromAngle(FVector::ZeroVector, 0.f, FVector(0.f, 200.f, 0.f)), 90.f, AngleTolerance);
	TestEqual(TEXT("An attacker on the left (-Y) is at -90"), GetHitFromAngle(FVector::ZeroVector, 0.f, FVector(0.f, -200.f, 0.f)), -90.f, AngleTolerance);
	TestEqual(TEXT("An attacker behind is at 180"), FMath::Abs(GetHitFromAngle(FVector::ZeroVector, 0.f, FVector(-200.f, 0.f, 0.f))), 180.f, AngleTolerance);
	TestEqual(TEXT("The victim's facing turns the angle"), GetHitFromAngle(FVector::ZeroVector, 90.f, FVector(0.f, 200.f, 0.f)), 0.f, AngleTolerance);
	TestEqual(TEXT("The angle wraps across 180"), GetHitFromAngle(FVector::ZeroVector, 170.f, FVector(-200.f, -50.f, 0.f)), 24.04f, 0.05f);
	TestEqual(TEXT("Height does not change the angle"), GetHitFromAngle(FVector::ZeroVector, 0.f, FVector(100.f, 100.f, 500.f)), 45.f, AngleTolerance);
	TestEqual(TEXT("An attacker on the victim is at 0"), GetHitFromAngle(FVector(10.f, 10.f, 0.f), 30.f, FVector(10.f, 10.f, 80.f)), 0.f, AngleTolerance);
	return true;
}

bool FBFHitDirectionTest::RunTest(const FString& Parameters)
{
	using namespace BFHitReactionRulesTestData;
	using BFHitReactionRules::SelectHitDirection;

	TestEqual(TEXT("0 is Front"), SelectHitDirection(0.f, FrontLimit, BackLimit), EBFHitDirection::Front);
	TestEqual(TEXT("The front limit is Front"), SelectHitDirection(45.f, FrontLimit, BackLimit), EBFHitDirection::Front);
	TestEqual(TEXT("-45 is Front"), SelectHitDirection(-45.f, FrontLimit, BackLimit), EBFHitDirection::Front);
	TestEqual(TEXT("Just past the front limit on the right is Right"), SelectHitDirection(45.1f, FrontLimit, BackLimit), EBFHitDirection::Right);
	TestEqual(TEXT("90 is Right"), SelectHitDirection(90.f, FrontLimit, BackLimit), EBFHitDirection::Right);
	TestEqual(TEXT("-90 is Left"), SelectHitDirection(-90.f, FrontLimit, BackLimit), EBFHitDirection::Left);
	TestEqual(TEXT("Just before the back limit on the left is Left"), SelectHitDirection(-134.9f, FrontLimit, BackLimit), EBFHitDirection::Left);
	TestEqual(TEXT("The back limit is Back"), SelectHitDirection(135.f, FrontLimit, BackLimit), EBFHitDirection::Back);
	TestEqual(TEXT("-135 is Back"), SelectHitDirection(-135.f, FrontLimit, BackLimit), EBFHitDirection::Back);
	TestEqual(TEXT("180 is Back"), SelectHitDirection(180.f, FrontLimit, BackLimit), EBFHitDirection::Back);
	TestEqual(TEXT("An unwound 270 is Left"), SelectHitDirection(270.f, FrontLimit, BackLimit), EBFHitDirection::Left);
	TestEqual(TEXT("Limits are data: 60 is Front with a 60 front limit"), SelectHitDirection(60.f, 60.f, 120.f), EBFHitDirection::Front);
	TestEqual(TEXT("Limits are data: 125 is Back with a 120 back limit"), SelectHitDirection(-125.f, 60.f, 120.f), EBFHitDirection::Back);
	return true;
}

bool FBFCanStartDuringHitReactionTest::RunTest(const FString& Parameters)
{
	using BFHitReactionRules::CanStartDuringHitReaction;

	const FGameplayTag HitReact = BFGameplayTags::State_HitReact;
	const FGameplayTag DodgeWindow = BFGameplayTags::State_CancelWindow_Dodge;
	const FGameplayTag AttackWindow = BFGameplayTags::State_CancelWindow_Attack;

	FGameplayTagContainer Idle;
	FGameplayTagContainer Reacting(HitReact);
	FGameplayTagContainer ReactingDodgeOpen(HitReact);
	ReactingDodgeOpen.AddTag(DodgeWindow);
	FGameplayTagContainer WindowWithoutReaction(DodgeWindow);

	TestTrue(TEXT("Without a hit reaction anything starts"), CanStartDuringHitReaction(Idle, HitReact, DodgeWindow));
	TestTrue(TEXT("A cancel window alone does not block"), CanStartDuringHitReaction(WindowWithoutReaction, HitReact, AttackWindow));
	TestFalse(TEXT("A hit reaction blocks before the window"), CanStartDuringHitReaction(Reacting, HitReact, DodgeWindow));
	TestTrue(TEXT("The dodge window lets a dodge start"), CanStartDuringHitReaction(ReactingDodgeOpen, HitReact, DodgeWindow));
	TestFalse(TEXT("The dodge window does not let an attack start"), CanStartDuringHitReaction(ReactingDodgeOpen, HitReact, AttackWindow));
	TestFalse(TEXT("Without a cancel window tag the ability never starts during a hit reaction"), CanStartDuringHitReaction(ReactingDodgeOpen, HitReact, FGameplayTag()));
	return true;
}

bool FBFHPChangeTest::RunTest(const FString& Parameters)
{
	using BFDamageRules::ClassifyHPChange;

	TestEqual(TEXT("A loss that leaves HP is Damaged"), ClassifyHPChange(100.f, 40.f), EBFHPChange::Damaged);
	TestEqual(TEXT("A loss to 0 is OutOfHP"), ClassifyHPChange(100.f, 0.f), EBFHPChange::OutOfHP);
	TestEqual(TEXT("A loss below 0 is OutOfHP"), ClassifyHPChange(10.f, -5.f), EBFHPChange::OutOfHP);
	TestEqual(TEXT("No change is None"), ClassifyHPChange(100.f, 100.f), EBFHPChange::None);
	TestEqual(TEXT("A heal is None"), ClassifyHPChange(40.f, 100.f), EBFHPChange::None);
	TestEqual(TEXT("A hit on 0 HP is None"), ClassifyHPChange(0.f, 0.f), EBFHPChange::None);
	return true;
}

bool FBFHitGradeRuleTest::RunTest(const FString& Parameters)
{
	using namespace BFHitReactionRulesTestData;
	using namespace BFHitReactionRules;

	for (const EBFHitDirection Direction : { EBFHitDirection::Front, EBFHitDirection::Back, EBFHitDirection::Left, EBFHitDirection::Right })
	{
		const FString Name = UEnum::GetValueAsString(Direction);
		const FBFHitGradeReaction Stagger = SelectGradeReaction(EBFHitGrade::Stagger, Direction);
		TestTrue(*FString::Printf(TEXT("Stagger from %s keeps the hit direction and does not turn"), *Name),
			Stagger.Grade == EBFHitGrade::Stagger && Stagger.Direction == Direction && !Stagger.bTurnToAttacker);
		const FBFHitGradeReaction SmallBlow = SelectGradeReaction(EBFHitGrade::SmallBlow, Direction);
		TestTrue(*FString::Printf(TEXT("SmallBlow from %s turns to the attacker and plays the front clip"), *Name),
			SmallBlow.Grade == EBFHitGrade::SmallBlow && SmallBlow.Direction == EBFHitDirection::Front && SmallBlow.bTurnToAttacker);
		const FBFHitGradeReaction LargeBlow = SelectGradeReaction(EBFHitGrade::LargeBlow, Direction);
		TestTrue(*FString::Printf(TEXT("LargeBlow from %s keeps the hit direction and does not turn"), *Name),
			LargeBlow.Grade == EBFHitGrade::LargeBlow && LargeBlow.Direction == Direction && !LargeBlow.bTurnToAttacker);
		const FBFHitGradeReaction Faceplant = SelectGradeReaction(EBFHitGrade::Faceplant, Direction);
		TestTrue(*FString::Printf(TEXT("Faceplant from %s plays the one clip and does not turn"), *Name),
			Faceplant.Grade == EBFHitGrade::Faceplant && Faceplant.Direction == EBFHitDirection::Front && !Faceplant.bTurnToAttacker);
	}

	TestTrue(TEXT("No source object reads as stagger"), GetHitGrade(nullptr) == EBFHitGrade::Stagger);
	UBFAttackDefinition* Attack = NewObject<UBFAttackDefinition>();
	TestTrue(TEXT("A new attack definition is stagger"), GetHitGrade(Attack) == EBFHitGrade::Stagger);
	Attack->HitGrade = EBFHitGrade::LargeBlow;
	TestTrue(TEXT("The attack definition grade is read"), GetHitGrade(Attack) == EBFHitGrade::LargeBlow);
	TestTrue(TEXT("An object that is not an attack definition reads as stagger"), GetHitGrade(GetTransientPackage()) == EBFHitGrade::Stagger);

	TestEqual(TEXT("An attacker ahead keeps yaw 0"), GetYawToward(FVector::ZeroVector, FVector(200.f, 0.f, 0.f), 30.f), 0.f, AngleTolerance);
	TestEqual(TEXT("An attacker on the right is yaw 90"), GetYawToward(FVector::ZeroVector, FVector(0.f, 200.f, 50.f), 0.f), 90.f, AngleTolerance);
	TestEqual(TEXT("An attacker behind is yaw 180"), FMath::Abs(GetYawToward(FVector(100.f, 0.f, 0.f), FVector(-100.f, 0.f, 0.f), 0.f)), 180.f, AngleTolerance);
	TestEqual(TEXT("An attacker on top keeps the current yaw"), GetYawToward(FVector::ZeroVector, FVector(0.f, 0.f, 200.f), 42.f), 42.f, AngleTolerance);
	return true;
}

#endif
