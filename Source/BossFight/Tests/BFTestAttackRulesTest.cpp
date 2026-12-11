#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Combat/BFHitReactionRules.h"
#include "Tests/BFTestAttackRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTestAttackParseTest, "BossFight.Cheat.TestAttack.Parse",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTestAttackPlacementTest, "BossFight.Cheat.TestAttack.Placement",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFTestAttackParseTest::RunTest(const FString& Parameters)
{
	using namespace BFTestAttackRules;

	const TOptional<FBFTestAttackCommand> Empty = ParseCommand({});
	TestTrue(TEXT("No argument turns it off"), Empty.IsSet() && Empty->bOff);
	const TOptional<FBFTestAttackCommand> Off = ParseCommand({ TEXT("OFF") });
	TestTrue(TEXT("off turns it off"), Off.IsSet() && Off->bOff);

	const TOptional<FBFTestAttackCommand> Interval = ParseCommand({ TEXT("1.5") });
	if (TestTrue(TEXT("An interval alone parses"), Interval.IsSet()))
	{
		TestFalse(TEXT("It turns it on"), Interval->bOff);
		TestEqual(TEXT("Interval"), Interval->IntervalSeconds, 1.5f);
		TestEqual(TEXT("Default attack power"), Interval->AttackPower, AttackPower);
		TestTrue(TEXT("Default direction is front"), Interval->Direction == EBFHitDirection::Front && !Interval->bRotate);
	}

	const TOptional<FBFTestAttackCommand> Full = ParseCommand({ TEXT("3"), TEXT("40"), TEXT("Left") });
	if (TestTrue(TEXT("All three arguments parse"), Full.IsSet()))
	{
		TestEqual(TEXT("Interval"), Full->IntervalSeconds, 3.f);
		TestEqual(TEXT("Attack power"), Full->AttackPower, 40.f);
		TestTrue(TEXT("Direction"), Full->Direction == EBFHitDirection::Left && !Full->bRotate);
	}
	const TOptional<FBFTestAttackCommand> Rotate = ParseCommand({ TEXT("1"), TEXT("10"), TEXT("rotate") });
	TestTrue(TEXT("rotate starts from the front"), Rotate.IsSet() && Rotate->bRotate && Rotate->Direction == EBFHitDirection::Front);

	TestFalse(TEXT("A zero interval is rejected"), ParseCommand({ TEXT("0") }).IsSet());
	TestFalse(TEXT("A word for the interval is rejected"), ParseCommand({ TEXT("fast") }).IsSet());
	TestFalse(TEXT("A negative attack power is rejected"), ParseCommand({ TEXT("1"), TEXT("-5") }).IsSet());
	TestFalse(TEXT("An unknown direction is rejected"), ParseCommand({ TEXT("1"), TEXT("5"), TEXT("up") }).IsSet());
	TestTrue(TEXT("The guard cost defaults to 30 and the guard hit to small"), Full.IsSet() && Full->GuardStaminaCost == GuardStaminaCost && GuardStaminaCost == 30.f
		&& Full->GuardHitSize == EBFGuardHitSize::Small);
	const TOptional<FBFTestAttackCommand> Guard = ParseCommand({ TEXT("2"), TEXT("100"), TEXT("front"), TEXT("45"), TEXT("Large") });
	if (TestTrue(TEXT("All five arguments parse"), Guard.IsSet()))
	{
		TestEqual(TEXT("Guard cost"), Guard->GuardStaminaCost, 45.f);
		TestTrue(TEXT("Guard hit size"), Guard->GuardHitSize == EBFGuardHitSize::Large);
	}
	const TOptional<FBFTestAttackCommand> FreeGuard = ParseCommand({ TEXT("2"), TEXT("100"), TEXT("front"), TEXT("0") });
	TestTrue(TEXT("A zero guard cost parses"), FreeGuard.IsSet() && FreeGuard->GuardStaminaCost == 0.f && FreeGuard->GuardHitSize == EBFGuardHitSize::Small);
	TestFalse(TEXT("A word for the guard cost is rejected"), ParseCommand({ TEXT("1"), TEXT("5"), TEXT("front"), TEXT("x") }).IsSet());
	TestFalse(TEXT("A negative guard cost is rejected"), ParseCommand({ TEXT("1"), TEXT("5"), TEXT("front"), TEXT("-3") }).IsSet());
	TestFalse(TEXT("An unknown guard hit size is rejected"), ParseCommand({ TEXT("1"), TEXT("5"), TEXT("front"), TEXT("30"), TEXT("huge") }).IsSet());
	TestTrue(TEXT("The hit grade defaults to stagger"), Full.IsSet() && Full->HitGrade == EBFHitGrade::Stagger);
	const TOptional<FBFTestAttackCommand> Graded = ParseCommand({ TEXT("2"), TEXT("100"), TEXT("front"), TEXT("30"), TEXT("large"), TEXT("SmallBlow") });
	TestTrue(TEXT("A sixth argument sets the hit grade"), Graded.IsSet() && Graded->HitGrade == EBFHitGrade::SmallBlow);
	TestTrue(TEXT("largeblow parses"), ParseCommand({ TEXT("1"), TEXT("5"), TEXT("back"), TEXT("30"), TEXT("small"), TEXT("largeblow") }).IsSet());
	TestTrue(TEXT("faceplant parses"), ParseCommand({ TEXT("1"), TEXT("5"), TEXT("front"), TEXT("30"), TEXT("small"), TEXT("FACEPLANT") }).IsSet());
	TestTrue(TEXT("stagger parses"), ParseCommand({ TEXT("1"), TEXT("5"), TEXT("front"), TEXT("30"), TEXT("small"), TEXT("stagger") }).IsSet());
	TestFalse(TEXT("An unknown hit grade is rejected"), ParseCommand({ TEXT("1"), TEXT("5"), TEXT("front"), TEXT("30"), TEXT("small"), TEXT("x") }).IsSet());
	TestFalse(TEXT("A seventh argument is rejected"), ParseCommand({ TEXT("1"), TEXT("5"), TEXT("front"), TEXT("30"), TEXT("small"), TEXT("stagger"), TEXT("x") }).IsSet());

	TestTrue(TEXT("rotate goes front, right, back, left and back to front"),
		GetNextDirection(EBFHitDirection::Front) == EBFHitDirection::Right && GetNextDirection(EBFHitDirection::Right) == EBFHitDirection::Back
		&& GetNextDirection(EBFHitDirection::Back) == EBFHitDirection::Left && GetNextDirection(EBFHitDirection::Left) == EBFHitDirection::Front);
	return true;
}

bool FBFTestAttackPlacementTest::RunTest(const FString& Parameters)
{
	using namespace BFTestAttackRules;
	constexpr float FrontLimit = 45.f;
	constexpr float BackLimit = 135.f;

	for (const EBFHitDirection Direction : { EBFHitDirection::Front, EBFHitDirection::Back, EBFHitDirection::Left, EBFHitDirection::Right })
	{
		const FString Name = UEnum::GetValueAsString(Direction);
		for (const float PlayerYaw : { 0.f, 70.f, -150.f })
		{
			const FVector PlayerLocation(300.f, -120.f, 90.f);
			const FRotator Yaw(0.f, PlayerYaw, 0.f);
			const FVector ChestOffset(4.f, -2.f, 52.f);
			const FBFTestAttackPlacement Placement = MakePlacement(Direction, AttackerDistance, ChestOffset);
			const FVector Attacker = PlayerLocation + Yaw.RotateVector(Placement.AttackerOffset);
			const float Angle = BFHitReactionRules::GetHitFromAngle(PlayerLocation, PlayerYaw, Attacker);
			TestTrue(*FString::Printf(TEXT("%s at yaw %.0f reads as the same hit direction"), *Name, PlayerYaw),
				BFHitReactionRules::SelectHitDirection(Angle, FrontLimit, BackLimit) == Direction);
			const FVector Start = Attacker + Yaw.RotateVector(Placement.SweepStart);
			const FVector End = Attacker + Yaw.RotateVector(Placement.SweepEnd);
			const FVector Chest = PlayerLocation + Yaw.RotateVector(ChestOffset);
			TestTrue(*FString::Printf(TEXT("%s at yaw %.0f is one sphere on the chest bone"), *Name, PlayerYaw), Start.Equals(Chest, 0.01f) && End.Equals(Chest, 0.01f));
		}
	}
	return true;
}

#endif
