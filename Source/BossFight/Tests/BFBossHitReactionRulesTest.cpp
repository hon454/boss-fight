#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Boss/BFBossHitReactionRules.h"
#include "TwoBoneIK.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossHitReactionSpringTest, "BossFight.Dragon.HitReaction.Rules.Spring",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossHitReactionPushTest, "BossFight.Dragon.HitReaction.Rules.Push",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossHitReactionReachTest, "BossFight.Dragon.HitReaction.Rules.Reach",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossHitReactionKneeTest, "BossFight.Dragon.HitReaction.Rules.Knee",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossHitReactionWindowTest, "BossFight.Dragon.HitReaction.Rules.Window",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossHitReactionSpringTest::RunTest(const FString& Parameters)
{
	using namespace BFBossHitReactionRules;

	constexpr double Frequency = 1.5;
	constexpr double Damping = 0.45;
	constexpr double Distance = 90.0;
	const auto Run = [](double Step, double Seconds, double& OutPeak)
	{
		FBFFlinchSpring Spring;
		Spring.Velocity = FVector::ForwardVector * KickSpeed(Distance, Frequency, Damping);
		OutPeak = 0.0;
		for (int32 Index = 0; Index < FMath::RoundToInt32(Seconds / Step); ++Index)
		{
			StepSpring(Spring, Step, Frequency, Damping);
			OutPeak = FMath::Max(OutPeak, Spring.Position.X);
		}
		return Spring.Position.X;
	};

	double Peak = 0.0;
	const double Fine = Run(1.0 / 240.0, 0.5, Peak);
	TestNearlyEqual(TEXT("A kick peaks at its distance"), Peak, Distance, 0.1);
	const double Coarse = Run(1.0 / 30.0, 0.5, Peak);
	TestNearlyEqual(TEXT("30 and 240 frames per second reach the same place"), Coarse, Fine, 1.e-6);
	const double Late = Run(1.0 / 60.0, 1.0, Peak);
	TestTrue(FString::Printf(TEXT("After one second less than a tenth is left (%.2f cm)"), Late), FMath::Abs(Late) <= Distance * 0.1);
	return true;
}

bool FBFBossHitReactionPushTest::RunTest(const FString& Parameters)
{
	using namespace BFBossHitReactionRules;

	const FVector Away = PushDirection(FVector::ZeroVector, FVector(100.0, 0.0, 300.0), FVector::BackwardVector, 0.0);
	TestTrue(TEXT("The push goes level, away from the attacker"), Away.Equals(FVector::ForwardVector, 1.e-6));
	TestTrue(TEXT("The upward bias tilts the push up"), PushDirection(FVector::ZeroVector, FVector(100.0, 0.0, 0.0), FVector::BackwardVector, 0.5).Z > 0.4);
	const FVector Under = PushDirection(FVector::ZeroVector, FVector(0.0, 0.0, 300.0), FVector::BackwardVector, 0.0);
	TestTrue(TEXT("Right above the attacker the impact normal decides"), Under.Equals(FVector::ForwardVector, 1.e-6));

	const FVector Pivot(0.0, 0.0, 100.0);
	const FVector End(200.0, 0.0, 100.0);
	const FQuat Rotation = PushRotation(Pivot, End, FVector(0.0, 10.0, 0.0), 10.0, 1.0);
	TestNearlyEqual(TEXT("The end moves by the push"), (Pivot + Rotation.RotateVector(End - Pivot)).Y, 10.0, 0.05);
	TestTrue(TEXT("A push along the arm does not turn it"), PushRotation(Pivot, End, FVector(10.0, 0.0, 0.0), 10.0, 1.0).IsIdentity());
	TestNearlyEqual(TEXT("A full push turns the bone to the limit"), PushRotation(Pivot, End, FVector(0.0, 500.0, 0.0), 500.0, 0.1).GetAngle(), 0.1, 1.e-6);
	TestNearlyEqual(TEXT("A tenth of that push turns it a tenth as far"), PushRotation(Pivot, End, FVector(0.0, 50.0, 0.0), 500.0, 0.1).GetAngle(), 0.01, 1.e-6);

	TestEqual(TEXT("A sum within the limit is not scaled"), StackScale(100.0, 117.0), 1.0);
	TestNearlyEqual(TEXT("A sum past the limit is scaled to it"), StackScale(234.0, 117.0) * 234.0, 117.0, 1.e-6);
	return true;
}

bool FBFBossHitReactionReachTest::RunTest(const FString& Parameters)
{
	using namespace BFBossHitReactionRules;

	constexpr double Upper = 70.0;
	constexpr double Lower = 50.0;
	constexpr double NoLimit = 1000.0;
	// A leg that stands upright and is pushed up by Push.
	const auto Leg = [](double ClipDistance, double Push) { return FBFLegReach{ FVector(0.0, 0.0, ClipDistance + Push), FVector::ZeroVector, Upper, Lower, ClipDistance }; };
	const auto Bend = [](double Distance) { return FMath::Acos(FMath::Clamp((Distance * Distance - Upper * Upper - Lower * Lower) / (2.0 * Upper * Lower), -1.0, 1.0)); };

	TestTrue(TEXT("Without a flinch the body stays"), ReachCorrection({ Leg(100.0, 0.0), Leg(120.0, 0.0) }, NoLimit).Equals(FVector::ZeroVector, 1.e-6));
	TestTrue(TEXT("A bent leg lets the body move"), ReachCorrection({ Leg(90.0, 4.0) }, NoLimit).Equals(FVector::ZeroVector, 1.e-6));
	TestTrue(TEXT("A straight leg holds the body at its foot"), ReachCorrection({ Leg(90.0, 0.0), Leg(120.0, 10.0) }, NoLimit).Equals(FVector(0.0, 0.0, -10.0), 1.e-6));
	TestNearlyEqual(TEXT("The pull stops at the limit"), ReachCorrection({ Leg(120.0, 10.0) }, 4.0).Size(), 4.0, 1.e-6);

	constexpr double PushStep = 1.0;
	for (const double ClipDistance : { 80.0, 100.0, 115.0, 119.0, 120.0 })
	{
		double Largest = 0.0;
		double Most = -UE_BIG_NUMBER;
		double Least = UE_BIG_NUMBER;
		TOptional<double> Last;
		for (double Push = -40.0; Push <= 40.0; Push += PushStep)
		{
			const FBFLegReach Pushed = Leg(ClipDistance, Push);
			const double Now = Bend(Pushed.Hip.Z + ReachCorrection({ Pushed }, NoLimit).Z);
			Largest = Last ? FMath::Max(Largest, FMath::Abs(Now - *Last)) : 0.0;
			Most = FMath::Max(Most, Now);
			Least = FMath::Min(Least, Now);
			Last = Now;
		}
		const double Clip = Bend(ClipDistance);
		const FString Label = FString::Printf(TEXT("A leg bent by %.2f in the clip"), Clip);
		TestTrue(FString::Printf(TEXT("%s: a flinch folds it a little (%.2f)"), *Label, Most), Most > Clip + 0.1 && Most < Clip + 0.36);
		TestTrue(FString::Printf(TEXT("%s: a flinch does not pull it straight (%.2f)"), *Label, Least), Least >= Clip * 0.5 - 1.e-3);
		TestTrue(FString::Printf(TEXT("%s: the bend follows the push (%.3f in one step)"), *Label, Largest), Largest <= 0.25);
	}
	return true;
}

bool FBFBossHitReactionKneeTest::RunTest(const FString& Parameters)
{
	using namespace BFBossHitReactionRules;

	const FVector Side = FVector::ForwardVector;
	const auto Solve = [&Side](const FBFLegPose& Clip, const FBFLegPose& Flinched)
	{
		FVector Knee;
		FVector Foot;
		AnimationCore::SolveTwoBoneIK(Flinched.Hip, Flinched.Knee, Flinched.Foot, KneeAim(Clip, Flinched, Side), Flinched.Foot, Knee, Foot, FVector::Dist(Clip.Hip, Clip.Knee),
			FVector::Dist(Clip.Knee, Clip.Foot), false, 1.0, 1.0);
		return Knee;
	};

	const FBFLegPose Bent = { FVector(0.0, 0.0, 200.0), FVector(60.0, 0.0, 100.0), FVector::ZeroVector };
	const FBFLegPose Turned = { Bent.Hip, FVector(20.0, 57.0, 100.0), Bent.Foot };
	const FBFLegPose Straight = { Bent.Hip, FVector(0.5, 0.0, 100.0), Bent.Foot };
	const FBFLegPose BentBack = { Bent.Hip, FVector(-1.0, 0.5, 100.0), Bent.Foot };
	for (const FBFLegPose& Clip : { Bent, Turned, Straight, BentBack })
	{
		TestTrue(FString::Printf(TEXT("Without a flinch the knee at %s stays"), *Clip.Knee.ToCompactString()), Solve(Clip, Clip).Equals(Clip.Knee, 0.01));
	}
	const FVector Pushed(45.0, 40.0, 100.0);
	TestTrue(TEXT("A push to the side turns a bent knee all the way"), KneeAim(Bent, { Bent.Hip, Pushed, Bent.Foot }, Side).Equals(Pushed, 1.e-6));

	// The body sinks 20 cm, which bends the straight leg, and the push takes the knee from the side it bends to across the line.
	constexpr double PushStep = 5.0;
	FVector Last = FVector::ZeroVector;
	double Largest = 0.0;
	double LeastSide = UE_BIG_NUMBER;
	for (double Push = 40.0; Push >= -40.0; Push -= PushStep)
	{
		const FVector Knee = Solve(Straight, { FVector(0.0, 0.0, 180.0), FVector(Push, Push * 0.1, 80.0), Straight.Foot });
		Largest = Push < 40.0 ? FMath::Max(Largest, FVector::Dist(Knee, Last)) : Largest;
		LeastSide = FMath::Min(LeastSide, Knee.X);
		Last = Knee;
	}
	TestTrue(FString::Printf(TEXT("The knee keeps to its side of a leg that was straight (%.1f cm)"), LeastSide), LeastSide > 20.0);
	TestTrue(FString::Printf(TEXT("The knee does not snap over (%.1f cm in one step)"), Largest), Largest <= PushStep * 2.0);
	return true;
}

bool FBFBossHitReactionWindowTest::RunTest(const FString& Parameters)
{
	using namespace BFBossHitReactionRules;

	constexpr double Fade = 0.1;
	const FFloatInterval Window(1.f, 1.5f);
	constexpr double Move = 0.02;
	const auto At = [&Window](double Start, double Position, double Rate = 1.0) { return WindowWeight(Start, Position, Move * Rate, Window, Fade * Rate); };
	TestEqual(TEXT("Long before the window the flinch is whole"), At(0.4, 0.5), 1.0);
	TestEqual(TEXT("At the start of the fade the flinch is whole"), At(0.86, 0.88), 1.0, 1.e-4);
	TestEqual(TEXT("Half way through the fade the flinch is half"), At(0.91, 0.93), 0.5, 1.e-4);
	TestEqual(TEXT("One frame before the opening the flinch is gone"), At(0.96, 0.98), 0.0, 1.e-6);
	TestEqual(TEXT("When the next frame can pass the opening the flinch is gone"), At(0.965, 0.985), 0.0);
	TestEqual(TEXT("At the opening the flinch is gone"), At(0.98, 1.0), 0.0);
	TestEqual(TEXT("In the window the flinch is gone"), At(1.2, 1.3), 0.0);
	TestEqual(TEXT("The frame that passes the end still counts"), At(1.49, 1.52), 0.0);
	TestEqual(TEXT("After the window the flinch may come back"), At(1.52, 1.54), 1.0);
	TestEqual(TEXT("A montage at double rate fades over twice the montage time"), At(0.82, 0.86, 2.0), 0.5, 1.e-4);
	TestEqual(TEXT("A shot without a length counts in the frame that passes it"), WindowWeight(0.99, 1.01, Move, FFloatInterval(1.f, 1.f), Fade), 0.0);

	constexpr double SectionStart = 2.0;
	TestEqual(TEXT("A montage that plays on goes from its last position"), StretchStart(1.48, 0.04, 1.52, 1.5), 1.48);
	const double Jumped = StretchStart(0.79, 0.03, 2.02, SectionStart);
	TestEqual(TEXT("A jump starts at the section it lands in"), Jumped, SectionStart);
	TestEqual(TEXT("A window that the jump skips does not count"), At(Jumped, 2.02), 1.0);
	TestEqual(TEXT("Without the jump the same window counts"), At(StretchStart(0.79, 1.23, 2.02, SectionStart), 2.02), 0.0);
	const FFloatInterval AtLanding(2.01f, 2.3f);
	TestEqual(TEXT("A window at the landing counts"), WindowWeight(Jumped, 2.02, Move, AtLanding, Fade), 0.0);
	TestEqual(TEXT("A shot between the start of the section and the landing counts"), WindowWeight(Jumped, 2.02, Move, FFloatInterval(2.01f, 2.01f), Fade), 0.0);
	TestEqual(TEXT("A jump back does not reach before what was played"), StretchStart(1.9, 0.02, 1.4, 1.0), 1.38);

	// The montage jumps from the end of a section at 1.0 to 2.0 and moves by 0.05 in all, the first 0.03 before the jump.
	constexpr double LeftEnd = 1.0;
	const TOptional<FFloatInterval> Tail = StretchBeforeJump(0.97, 0.05, 2.02, LeftEnd);
	const auto AtTail = [&Tail](float Min, float Max) { return Tail ? WindowWeight(Tail->Min, Tail->Max, 0.0, FFloatInterval(Min, Max), 0.0) : -1.0; };
	TestFalse(TEXT("A montage that plays on has left nothing"), StretchBeforeJump(0.97, 0.05, 1.02, LeftEnd).IsSet());
	TestFalse(TEXT("A jump from the very end has left nothing"), StretchBeforeJump(0.9999, 0.02, 2.02, LeftEnd).IsSet());
	TestEqual(TEXT("A shot just before the jump counts"), AtTail(0.98f, 0.98f), 0.0);
	TestEqual(TEXT("A window that ends just before the jump counts"), AtTail(0.6f, 0.975f), 0.0);
	TestEqual(TEXT("A window that ended before the last frame does not count"), AtTail(0.6f, 0.9f), 1.0);
	TestEqual(TEXT("A shot at the start of the skipped section does not count"), AtTail(1.f, 1.f), 1.0);
	TestEqual(TEXT("A shot soon after the jump is skipped without a fade"), AtTail(1.01f, 1.01f), 1.0);

	TestEqual(TEXT("A falling weight falls at once"), StepWeight(1.0, 0.2, 1.0 / 60.0, Fade), 0.2);
	TestEqual(TEXT("A rising weight takes the fade"), StepWeight(0.0, 1.0, 0.05, Fade), 0.5, 1.e-6);
	TestEqual(TEXT("A rising weight stops at its target"), StepWeight(0.95, 1.0, 0.05, Fade), 1.0);
	return true;
}

#endif
