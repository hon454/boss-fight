#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFGameplayTags.h"
#include "Combat/BFDamageRules.h"
#include "Combat/BFGuardRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardArcTest, "BossFight.Guard.Rules.Arc",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardIsGuardingTest, "BossFight.Guard.Rules.IsGuarding",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardCanStartTest, "BossFight.Guard.Rules.CanStart",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardStaminaTest, "BossFight.Guard.Rules.Stamina",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardDamageTest, "BossFight.Guard.Rules.Damage",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardShieldBlendTest, "BossFight.Guard.Rules.ShieldBlend",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardHitSizeRuleTest, "BossFight.Guard.Rules.GuardHitSize",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFGuardRulesTestData
{
	constexpr float HalfAngle = 90.f;
}

bool FBFGuardArcTest::RunTest(const FString& Parameters)
{
	using namespace BFGuardRulesTestData;
	using BFGuardRules::IsInGuardArc;

	TestTrue(TEXT("Straight ahead is in the arc"), IsInGuardArc(0.f, HalfAngle));
	TestTrue(TEXT("45 is in the arc"), IsInGuardArc(45.f, HalfAngle));
	TestTrue(TEXT("The right edge (90) is in the arc"), IsInGuardArc(90.f, HalfAngle));
	TestTrue(TEXT("The left edge (-90) is in the arc"), IsInGuardArc(-90.f, HalfAngle));
	TestFalse(TEXT("Just past the right edge is outside"), IsInGuardArc(90.1f, HalfAngle));
	TestFalse(TEXT("Just past the left edge is outside"), IsInGuardArc(-90.1f, HalfAngle));
	TestFalse(TEXT("Behind is outside"), IsInGuardArc(180.f, HalfAngle));
	TestTrue(TEXT("An unwound 350 is -10 and in the arc"), IsInGuardArc(350.f, HalfAngle));
	TestFalse(TEXT("An unwound 200 is -160 and outside"), IsInGuardArc(200.f, HalfAngle));
	TestTrue(TEXT("The half angle is data: 50 is in a 60 arc"), IsInGuardArc(50.f, 60.f));
	TestFalse(TEXT("The half angle is data: 70 is outside a 60 arc"), IsInGuardArc(-70.f, 60.f));
	return true;
}

bool FBFGuardIsGuardingTest::RunTest(const FString& Parameters)
{
	using namespace BFGuardRulesTestData;
	using BFGuardRules::IsGuarding;

	const FGameplayTagContainer Idle;
	const FGameplayTagContainer Guarding(BFGameplayTags::State_Guard);
	const FGameplayTagContainer GuardHitOnly(BFGameplayTags::State_GuardHit);
	const FGameplayTagContainer GuardBreak(BFGameplayTags::State_GuardBreak);

	TestTrue(TEXT("A guard blocks a frontal hit"), IsGuarding(Guarding, BFGameplayTags::State_Guard, 10.f, HalfAngle));
	TestFalse(TEXT("A guard does not block a hit from behind"), IsGuarding(Guarding, BFGameplayTags::State_Guard, 170.f, HalfAngle));
	TestFalse(TEXT("No guard blocks nothing"), IsGuarding(Idle, BFGameplayTags::State_Guard, 0.f, HalfAngle));
	TestFalse(TEXT("A guard hit without the guard blocks nothing"), IsGuarding(GuardHitOnly, BFGameplayTags::State_Guard, 0.f, HalfAngle));
	TestFalse(TEXT("A Guard Break blocks nothing"), IsGuarding(GuardBreak, BFGameplayTags::State_Guard, 0.f, HalfAngle));
	return true;
}

bool FBFGuardCanStartTest::RunTest(const FString& Parameters)
{
	using BFGuardRules::CanStartGuard;

	FGameplayTagContainer ActionTags;
	ActionTags.AddTag(BFGameplayTags::State_Attack);
	ActionTags.AddTag(BFGameplayTags::State_Dodge);
	const FGameplayTag Window = BFGameplayTags::State_CancelWindow_Guard;

	FGameplayTagContainer Attacking(BFGameplayTags::State_Attack);
	FGameplayTagContainer AttackingWindowOpen(BFGameplayTags::State_Attack);
	AttackingWindowOpen.AddTag(Window);
	FGameplayTagContainer Dodging(BFGameplayTags::State_Dodge);
	FGameplayTagContainer DodgingMoveWindow(BFGameplayTags::State_Dodge);
	DodgingMoveWindow.AddTag(BFGameplayTags::State_CancelWindow_Move);
	FGameplayTagContainer DodgingWindowOpen(BFGameplayTags::State_Dodge);
	DodgingWindowOpen.AddTag(Window);

	TestTrue(TEXT("Idle starts a guard"), CanStartGuard(FGameplayTagContainer(), ActionTags, Window));
	TestFalse(TEXT("An attack blocks a guard"), CanStartGuard(Attacking, ActionTags, Window));
	TestTrue(TEXT("The guard window lets a guard start during an attack"), CanStartGuard(AttackingWindowOpen, ActionTags, Window));
	TestFalse(TEXT("A dodge blocks a guard"), CanStartGuard(Dodging, ActionTags, Window));
	TestFalse(TEXT("The move window alone does not let a guard start"), CanStartGuard(DodgingMoveWindow, ActionTags, Window));
	TestTrue(TEXT("The guard window lets a guard start during a dodge"), CanStartGuard(DodgingWindowOpen, ActionTags, Window));
	TestFalse(TEXT("Without a window tag an action always blocks"), CanStartGuard(AttackingWindowOpen, ActionTags, FGameplayTag()));
	return true;
}

bool FBFGuardStaminaTest::RunTest(const FString& Parameters)
{
	using BFGuardRules::GetGuardStaminaFloor;
	using BFGuardRules::ResolveGuardStamina;

	const float Floor = GetGuardStaminaFloor(105.f, 1.f);
	TestEqual(TEXT("The floor is -MaxStamina at scale 1"), Floor, -105.f);
	TestEqual(TEXT("A zero scale keeps the floor at 0"), GetGuardStaminaFloor(105.f, 0.f), 0.f);

	const FBFGuardStaminaResult Plenty = ResolveGuardStamina(105.f, 30.f, false, Floor);
	TestEqual(TEXT("A blocked hit takes the guard cost"), Plenty.NewStamina, 75.f);
	TestTrue(TEXT("Stamina left is a guard hit"), Plenty.Outcome == EBFGuardOutcome::GuardHit);

	const FBFGuardStaminaResult Exact = ResolveGuardStamina(30.f, 30.f, false, Floor);
	TestEqual(TEXT("Exact cost leaves 0"), Exact.NewStamina, 0.f);
	TestTrue(TEXT("Reaching 0 breaks the guard"), Exact.Outcome == EBFGuardOutcome::GuardBreak);

	const FBFGuardStaminaResult Over = ResolveGuardStamina(105.f, 135.f, false, Floor);
	TestEqual(TEXT("A cost past the Stamina left goes below 0 by the difference"), Over.NewStamina, -30.f);
	TestTrue(TEXT("Going below 0 breaks the guard"), Over.Outcome == EBFGuardOutcome::GuardBreak);

	const FBFGuardStaminaResult Bottom = ResolveGuardStamina(10.f, 1000.f, false, Floor);
	TestEqual(TEXT("Stamina stops at the floor"), Bottom.NewStamina, -105.f);
	TestTrue(TEXT("Hitting the floor breaks the guard"), Bottom.Outcome == EBFGuardOutcome::GuardBreak);

	const FBFGuardStaminaResult AtZero = ResolveGuardStamina(0.f, 30.f, false, Floor);
	TestEqual(TEXT("Blocking at 0 takes the cost below 0"), AtZero.NewStamina, -30.f);
	TestTrue(TEXT("Blocking at 0 breaks the guard"), AtZero.Outcome == EBFGuardOutcome::GuardBreak);

	const FBFGuardStaminaResult Below = ResolveGuardStamina(-30.f, 30.f, false, Floor);
	TestEqual(TEXT("Blocking below 0 goes further down"), Below.NewStamina, -60.f);
	TestTrue(TEXT("Blocking below 0 breaks the guard"), Below.Outcome == EBFGuardOutcome::GuardBreak);

	const FBFGuardStaminaResult FreeAtZero = ResolveGuardStamina(0.f, 0.f, false, Floor);
	TestTrue(TEXT("A free hit on empty Stamina breaks the guard"), FreeAtZero.Outcome == EBFGuardOutcome::GuardBreak);
	const FBFGuardStaminaResult Free = ResolveGuardStamina(10.f, 0.f, false, Floor);
	TestTrue(TEXT("A free hit with Stamina left is a guard hit"), Free.Outcome == EBFGuardOutcome::GuardHit);

	const FBFGuardStaminaResult NoFloor = ResolveGuardStamina(10.f, 30.f, false, 0.f);
	TestEqual(TEXT("A floor of 0 stops Stamina at 0"), NoFloor.NewStamina, 0.f);

	const FBFGuardStaminaResult Waived = ResolveGuardStamina(10.f, 30.f, true, Floor);
	TestEqual(TEXT("A waived cost keeps Stamina"), Waived.NewStamina, 10.f);
	TestTrue(TEXT("A waived cost never breaks"), Waived.Outcome == EBFGuardOutcome::GuardHit);

	const FBFGuardStaminaResult Negative = ResolveGuardStamina(50.f, -20.f, false, Floor);
	TestEqual(TEXT("A negative cost never heals"), Negative.NewStamina, 50.f);
	return true;
}

bool FBFGuardDamageTest::RunTest(const FString& Parameters)
{
	using BFDamageRules::CalculateGuardedPhysicalDamage;
	using BFDamageRules::ClassifyGuardedHPChange;

	TestEqual(TEXT("The shield takes 80 percent off"), CalculateGuardedPhysicalDamage(100.f, 1.f, 0.f, 0.8f), 20.f, 0.001f);
	TestEqual(TEXT("Body and shield negation multiply"), CalculateGuardedPhysicalDamage(100.f, 1.f, 0.1f, 0.8f), 18.f, 0.001f);
	TestEqual(TEXT("The attack multiplier still applies"), CalculateGuardedPhysicalDamage(100.f, 1.2f, 0.1f, 0.8f), 21.6f, 0.001f);
	TestEqual(TEXT("A full shield takes all damage"), CalculateGuardedPhysicalDamage(100.f, 1.f, 0.1f, 1.f), 0.f, 0.001f);
	TestEqual(TEXT("A shield above 1 never heals"), CalculateGuardedPhysicalDamage(100.f, 1.f, 0.f, 1.5f), 0.f, 0.001f);
	TestEqual(TEXT("A shield below 0 never adds damage"), CalculateGuardedPhysicalDamage(100.f, 1.f, 0.f, -1.f), 100.f, 0.001f);

	TestEqual(TEXT("A guarded loss that leaves HP sends no damage"), ClassifyGuardedHPChange(100.f, 80.f), EBFHPChange::None);
	TestEqual(TEXT("A guarded loss to 0 is still OutOfHP"), ClassifyGuardedHPChange(15.f, 0.f), EBFHPChange::OutOfHP);
	TestEqual(TEXT("A guarded hit with no loss is None"), ClassifyGuardedHPChange(100.f, 100.f), EBFHPChange::None);
	return true;
}

bool FBFGuardShieldBlendTest::RunTest(const FString& Parameters)
{
	using namespace BFGuardRules;

	const FTransform Rest(FRotator(53.29f, 179.57f, 13.85f), FVector(26.79f, -5.99f, -8.13f));
	const FTransform Guard(FRotator(3.050015f, 177.371917f, 0.605039f), FVector(6.299695f, 1.812488f, 0.637938f));
	const FTransform Bone(FRotator(10.f, 40.f, -20.f), FVector(30.f, -15.f, 120.f));
	const FTransform Offset = GetShieldGuardOffset(Rest, Guard);

	const FTransform AtGuard = BlendShieldRelativeTransform(Offset, 1.f) * Rest * Bone;
	const FTransform GuardWorld = Guard * Bone;
	TestTrue(TEXT("Alpha 1 puts the shield on the guard socket (location)"), AtGuard.GetLocation().Equals(GuardWorld.GetLocation(), 0.01f));
	TestTrue(TEXT("Alpha 1 puts the shield on the guard socket (rotation)"), AtGuard.GetRotation().AngularDistance(GuardWorld.GetRotation()) < FMath::DegreesToRadians(0.01f));

	const FTransform AtRest = BlendShieldRelativeTransform(Offset, 0.f);
	TestTrue(TEXT("Alpha 0 leaves the shield on the rest socket"), AtRest.Equals(FTransform::Identity, 0.0001f));

	const FTransform Half = BlendShieldRelativeTransform(Offset, 0.5f);
	TestTrue(TEXT("Alpha 0.5 is half way in location"), Half.GetLocation().Equals(Offset.GetLocation() * 0.5f, 0.01f));
	TestTrue(TEXT("Alpha above 1 clamps"), BlendShieldRelativeTransform(Offset, 2.f).Equals(BlendShieldRelativeTransform(Offset, 1.f), 0.0001f));
	TestTrue(TEXT("Alpha below 0 clamps"), BlendShieldRelativeTransform(Offset, -1.f).Equals(FTransform::Identity, 0.0001f));
	return true;
}

bool FBFGuardHitSizeRuleTest::RunTest(const FString& Parameters)
{
	using BFGuardRules::SelectGuardHitSize;

	for (const EBFGuardHitSize Size : { EBFGuardHitSize::Small, EBFGuardHitSize::Large })
	{
		const FString Name = UEnum::GetValueAsString(Size);
		TestTrue(*FString::Printf(TEXT("Stagger keeps the attack guard hit size %s"), *Name), SelectGuardHitSize(EBFHitGrade::Stagger, Size) == Size);
		for (const EBFHitGrade Grade : { EBFHitGrade::SmallBlow, EBFHitGrade::LargeBlow, EBFHitGrade::Faceplant })
		{
			TestTrue(*FString::Printf(TEXT("%s over %s is a large guard hit"), *UEnum::GetValueAsString(Grade), *Name), SelectGuardHitSize(Grade, Size) == EBFGuardHitSize::Large);
		}
	}
	return true;
}

#endif
