#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "BFFightBotRecord.h"
#include "BFFightBotRules.h"
#include "BFFightBotSubsystem.h"
#include "Math/RandomStream.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFightBotOptionsTest, "BossFight.Tuning.FightBot.OnlyWhenAsked", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFightBotNumbersTest, "BossFight.Tuning.FightBot.Numbers", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFightBotCountsTest, "BossFight.Tuning.FightBot.Counts", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFightBotEndsTest, "BossFight.Tuning.FightBot.StallAndLoss", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFightBotActionsTest, "BossFight.Tuning.FightBot.Actions", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFightBotWaitTest, "BossFight.Tuning.FightBot.WaitsForTheFade", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFightBotLookTest, "BossFight.Tuning.FightBot.TurnsSmoothly", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFFightBotTestData
{
	struct FCounts
	{
		int32 Attacks = 0;
		int32 Dodges = 0;
		int32 GuardFrames = 0;
		int32 Drinks = 0;
		TSet<FIntPoint> Ways;
	};

	// The boss attacks all the time and the bot stands at its body. The bot's steps away are not simulated.
	FCounts Fight(bool bMortal, bool bHoldsAttacks)
	{
		FBFFightBotView View;
		View.PartDistance = 100.f;
		View.ToBoss = FVector2D(1500.0, 0.0);
		View.bBossAttacks = true;
		View.bMortal = bMortal;
		View.bHoldsAttacks = bHoldsAttacks;
		FBFFightBotPlan Plan;
		FRandomStream Random(1);
		FCounts Counts;
		for (int32 Frame = 0; Frame < 180 * 60; ++Frame)
		{
			View.Seconds = Frame / 60.0;
			const FBFFightBotAction Action = BFFightBotRules::Decide(View, Plan, Random);
			Counts.Attacks += Action.bAttack ? 1 : 0;
			Counts.Dodges += Action.bDodge ? 1 : 0;
			Counts.GuardFrames += Action.bGuard ? 1 : 0;
			Counts.Drinks += Action.bFlask ? 1 : 0;
			Counts.Ways.Add(FIntPoint(FMath::RoundToInt32(Action.Move.X), FMath::RoundToInt32(Action.Move.Y)));
		}
		return Counts;
	}
}

bool FBFFightBotOptionsTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("No bot in a game that did not ask for it"), FBFFightBotOptions::Read(TEXT("/Game/Arena -windowed -BFSpeaker=0")).IsSet());
	const TOptional<FBFFightBotOptions> Plain = FBFFightBotOptions::Read(TEXT("-windowed -BFFightBot -log"));
	TestTrue(TEXT("Five fights without a number"), Plain.IsSet() && Plain->NumFights == 5 && !Plain->bCsv && !Plain->bHoldsAttacks);
	const TOptional<FBFFightBotOptions> Full = FBFFightBotOptions::Read(TEXT("-BFFightBot=2 -BFBotSeed=7 -BFBotCommit=abc -BFBotRecord=\"G:/a b/r.json\" -BFBotCsv -BFBotHoldAttacks"));
	TestTrue(TEXT("Every option is read"), Full.IsSet() && Full->NumFights == 2 && Full->Seed == 7 && Full->Commit == TEXT("abc") && Full->RecordFile == TEXT("G:/a b/r.json") && Full->bCsv && Full->bHoldsAttacks);
	return true;
}

bool FBFFightBotNumbersTest::RunTest(const FString& Parameters)
{
	TArray<float> FrameMs;
	FrameMs.Init(10.f, 198);
	FrameMs.Add(50.f);
	FrameMs.Add(30.f);
	TestEqual(TEXT("The slowest 2 of 200 frames, 40 ms on average"), BFFightBotRules::GetOnePercentLow(FrameMs), 25.f, 0.001f);
	TestEqual(TEXT("No frames"), BFFightBotRules::GetOnePercentLow({}), 0.f);

	FBFFightBotFight Fight;
	Fight.AddFrame(10, 20.f, TEXT("LineBreath"), 0.5);
	Fight.AddFrame(11, 33.4f, TEXT("LineBreath"), 0.52);
	Fight.AddFrame(12, 33.2f, FString(), 0.0);
	if (TestEqual(TEXT("Only the frame over 33.3 ms is a hitch"), Fight.Hitches.Num(), 1))
	{
		TestTrue(TEXT("The hitch has its frame, its start and its attack"), Fight.Hitches[0].Frame == 11 && FMath::IsNearlyEqual(Fight.Hitches[0].Seconds, 0.02, 1e-6) && Fight.Hitches[0].Attack == TEXT("LineBreath"));
	}
	TestEqual(TEXT("The fight is as long as its frames"), Fight.Seconds, 0.0866, 1e-6);
	return true;
}

bool FBFFightBotCountsTest::RunTest(const FString& Parameters)
{
	FBFFightBotLook Quiet;
	Quiet.BossHP = 1000.f;
	Quiet.PlayerHP = 500.f;
	FBFFightBotLook Busy;
	Busy.BossAttack = TEXT("Bite");
	Busy.BossHP = 900.f;
	Busy.PlayerHP = 400.f;
	Busy.bReacting = true;
	Busy.bDodging = true;

	FBFFightBotFight Fight;
	Fight.LowestPlayerHP = 500.f;
	const auto HasOneOfEach = [&Fight] { return Fight.Attacks.FindRef(TEXT("Bite")) == 1 && Fight.Attacks.Num() == 1 && Fight.HitsLanded == 1 && Fight.HitsTaken == 1 && Fight.Dodges == 1 && Fight.LowestPlayerHP == 400.f; };
	Fight.Count(Quiet, Busy);
	Fight.Count(Busy, Busy);
	Fight.Count(Busy, Quiet);
	TestTrue(TEXT("Each thing counts once, when it begins"), HasOneOfEach());
	Fight.Result = TEXT("win");
	Busy.PlayerHP = 300.f;
	Fight.Count(Quiet, Busy);
	TestTrue(TEXT("Nothing counts after the result"), HasOneOfEach());
	return true;
}

bool FBFFightBotEndsTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("A boss that loses HP is no stall"), BFFightBotRules::FindStall(89.0, 899.0) == EBFFightBotStall::None);
	TestTrue(TEXT("90 s without a loss of HP is a stall"), BFFightBotRules::FindStall(90.0, 100.0) == EBFFightBotStall::BossHPStands);
	TestTrue(TEXT("More than 15 min is a stall"), BFFightBotRules::FindStall(0.0, 900.1) == EBFFightBotStall::FightTooLong);

	TArray<int32> Mortal;
	for (int32 Fight = 0; Fight < 5; ++Fight)
	{
		if (BFFightBotRules::IsMortalFight(Fight, 5, !Mortal.IsEmpty()))
		{
			Mortal.Add(Fight);
		}
	}
	TestTrue(TEXT("The third of five fights is mortal and no other"), Mortal == TArray<int32>{ 2 });
	TestTrue(TEXT("The next fight is mortal when the bot won that one"), BFFightBotRules::IsMortalFight(3, 5, false));
	TestFalse(TEXT("A single fight is not mortal"), BFFightBotRules::IsMortalFight(0, 1, false));
	return true;
}

bool FBFFightBotActionsTest::RunTest(const FString& Parameters)
{
	using namespace BFFightBotTestData;
	const FCounts Usual = Fight(false, false);
	TestTrue(TEXT("The bot attacks, dodges, guards, drinks and steps away"), Usual.Attacks > 0 && Usual.Dodges > 0 && Usual.GuardFrames > 0 && Usual.Drinks > 0 && Usual.Ways.Contains(FIntPoint(-1, 0)));
	const FCounts Mortal = Fight(true, false);
	TestTrue(TEXT("In the mortal fight it only attacks and steps away"), Mortal.Attacks > 0 && Mortal.Ways.Contains(FIntPoint(-1, 0)) && Mortal.Dodges == 0 && Mortal.GuardFrames == 0 && Mortal.Drinks == 0);

	FBFFightBotView Behind;
	Behind.PartDistance = 100.f;
	Behind.PartYaw = 180.f;
	Behind.bLockedOn = true;
	FBFFightBotPlan Plan;
	Plan.Spacing = EBFFightBotSpacing::Melee;
	Plan.SpacingUntil = 60.0;
	FRandomStream Random(1);
	const FBFFightBotAction LockedOn = BFFightBotRules::Decide(Behind, Plan, Random);
	Behind.bLockedOn = false;
	const FBFFightBotAction LockedOff = BFFightBotRules::Decide(Behind, Plan, Random);
	TestTrue(TEXT("At the body it ends the lock-on first, then strikes the part behind it"), !LockedOn.bLockOn && !LockedOn.bAttack && LockedOff.bAttack && LockedOff.Move.X < 0.0);
	TestEqual(TEXT("A bot that holds its attacks never attacks"), Fight(false, true).Attacks, 0);
	return true;
}

bool FBFFightBotWaitTest::RunTest(const FString& Parameters)
{
	using namespace BFFightBotRules;
	TOptional<double> ClearSince;
	TestFalse(TEXT("It waits while the opening is black"), CanAct(1.f, EBFIntroPhase::Waiting, 10.0, ClearSince));
	TestFalse(TEXT("A long opening does not count"), CanAct(0.01f, EBFIntroPhase::Waiting, 20.0, ClearSince));
	TestFalse(TEXT("The wait begins in the first clear frame"), CanAct(0.f, EBFIntroPhase::Waiting, 30.0, ClearSince));
	TestFalse(TEXT("It still waits just before the end"), CanAct(0.f, EBFIntroPhase::Waiting, 30.0 + ActAfterClearSeconds - 0.01, ClearSince));
	TestTrue(TEXT("Then it acts, with the intro still to come"), CanAct(0.f, EBFIntroPhase::Waiting, 30.0 + ActAfterClearSeconds, ClearSince));

	for (const EBFIntroPhase Phase : { EBFIntroPhase::FadingOut, EBFIntroPhase::Playing, EBFIntroPhase::Ending, EBFIntroPhase::Black, EBFIntroPhase::FadingIn })
	{
		TestFalse(FString::Printf(TEXT("It waits in the intro phase %d"), static_cast<int32>(Phase)), CanAct(0.f, Phase, 40.0 + static_cast<int32>(Phase), ClearSince));
	}
	TestFalse(TEXT("The end of the intro begins the wait anew"), CanAct(0.f, EBFIntroPhase::Done, 50.0, ClearSince));
	TestTrue(TEXT("Then it acts in the fight"), CanAct(0.f, EBFIntroPhase::Done, 50.0 + ActAfterClearSeconds, ClearSince));
	TestFalse(TEXT("The opening of a retry stops it"), CanAct(1.f, EBFIntroPhase::Done, 60.0, ClearSince));
	return true;
}

bool FBFFightBotLookTest::RunTest(const FString& Parameters)
{
	// The stick at full tilt turns the camera by this much. The boss goes around the bot, stops and goes back.
	constexpr float DegreesPerSecond = 180.f;
	constexpr float DeltaSeconds = 1.f / 60.f;
	float Tilt = 0.f;
	float Yaw = 0.f;
	float BossYaw = 90.f;
	float LargestJump = 0.f;
	for (int32 Frame = 0; Frame < 360; ++Frame)
	{
		BossYaw += (Frame < 120 ? 60.f : Frame < 240 ? 0.f : -60.f) * DeltaSeconds;
		const float Held = Tilt;
		Tilt = BFFightBotRules::StepLookStick(Tilt, FMath::FindDeltaAngleDegrees(Yaw, BossYaw), DeltaSeconds);
		LargestJump = FMath::Max(LargestJump, FMath::Abs(Tilt - Held) * DegreesPerSecond * DeltaSeconds);
		Yaw += Tilt * DegreesPerSecond * DeltaSeconds;
	}
	TestTrue(FString::Printf(TEXT("The turn of one frame is close to that of the frame before (%.2f degrees)"), LargestJump), LargestJump < 0.5f);
	TestTrue(TEXT("The bot keeps up with the boss"), FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, BossYaw)) < 20.f);
	return true;
}

#endif
