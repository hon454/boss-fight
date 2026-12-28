#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Boss/BFBossLookAtRules.h"
#include "Boss/BFBossLookAtSettings.h"
#include "Boss/BFBossWatchSettings.h"

namespace BFBossLookAtRulesTestData
{
	FBFBossLookAtLimits MakeLimits(EBFBossLookAtBeyondLimit BeyondLimit)
	{
		FBFBossLookAtLimits Limits;
		Limits.YawLimitDegrees = 60.f;
		Limits.PitchUpLimitDegrees = 20.f;
		Limits.PitchDownLimitDegrees = 40.f;
		Limits.BeyondLimit = BeyondLimit;
		return Limits;
	}

	constexpr float TickSeconds = 1.f / 60.f;

	FBFBossLookAtGoal MakeGoal(const FBFBossLookAtAngles& Angles, float Weight, TConstArrayView<float> Shares, float BlendSeconds)
	{
		FBFBossLookAtGoal Goal;
		Goal.Angles = Angles;
		Goal.Weight = Weight;
		Goal.Neck.Shares = TArray<float>(Shares);
		Goal.FollowDegreesPerSecond = 60.f;
		Goal.BlendSeconds = BlendSeconds;
		return Goal;
	}

	float Distance(const FBFBossLookAtAngles& A, const FBFBossLookAtAngles& B) { return FVector2D(A.Yaw - B.Yaw, A.Pitch - B.Pitch).Size(); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossLookAtMotionTest, "BossFight.Dragon.LookAt.Motion",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossLookAtEasedFollowTest, "BossFight.Dragon.LookAt.EasedFollow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossLookAtInAttackTest, "BossFight.Dragon.LookAt.InAttack",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossLookAtAnglesTest, "BossFight.Dragon.LookAt.Angles",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossLookAtAnglesTest::RunTest(const FString& Parameters)
{
	using namespace BFBossLookAtRules;
	using namespace BFBossLookAtRulesTestData;

	const FBFBossLookAtAngles Ahead = AnglesToTarget(FVector::ZeroVector, FVector(100.f, 0.f, 0.f));
	TestEqual(TEXT("Straight ahead is yaw 0"), Ahead.Yaw, 0.f);
	TestEqual(TEXT("Straight ahead is pitch 0"), Ahead.Pitch, 0.f);
	TestEqual(TEXT("Right side is yaw 90"), AnglesToTarget(FVector::ZeroVector, FVector(0.f, 100.f, 0.f)).Yaw, 90.f, 0.01f);
	TestEqual(TEXT("Below is negative pitch"), AnglesToTarget(FVector::ZeroVector, FVector(100.f, 0.f, -100.f)).Pitch, -45.f, 0.01f);
	TestEqual(TEXT("Behind left is yaw -150"), AnglesToTarget(FVector::ZeroVector, FVector(-FMath::Sqrt(3.f), -1.f, 0.f)).Yaw, -150.f, 0.01f);

	// The mouth is 9 m ahead of the boss's origin and 3 m above the target.
	const FVector Mouth(900.0, 0.0, 300.0);
	const FBFBossLookAtNearest Nearest{ 1700.f, 400.f };
	const auto Aim = [&Mouth, &Nearest](const FVector& Target) { return AnglesToTarget(FVector::ZeroVector, AimDirection(Mouth, Target, Nearest)); };
	const FVector Far(1700.0, 500.0, 0.0);
	TestTrue(TEXT("A target farther away is aimed at where it is"), AimDirection(Mouth, Far, Nearest) == Far - Mouth);
	TestTrue(TEXT("Without nearest distances every target is aimed at where it is"), AimDirection(Mouth, FVector(950.0, 10.0, 0.0), {}) == FVector(50.0, 10.0, -300.0));
	const float LowestPitch = Aim(FVector(1700.0, 0.0, 0.0)).Pitch;
	for (const double Forward : { -500.0, 0.0, 600.0, 900.0, 1100.0, 1400.0 })
	{
		TestTrue(FString::Printf(TEXT("A target %.0f cm ahead is no lower than one at the nearest distance"), Forward), Aim(FVector(Forward, 0.0, 0.0)).Pitch >= LowestPitch - 0.01f);
		TestEqual(FString::Printf(TEXT("A target %.0f cm ahead leaves the head straight"), Forward), Aim(FVector(Forward, 0.0, 0.0)).Yaw, 0.f, 0.01f);
	}
	TestEqual(TEXT("The nearest pitch distance does not change the yaw"), Aim(FVector(1400.0, 200.0, 0.0)).Yaw, AnglesToTarget(Mouth, FVector(1400.0, 200.0, 0.0)).Yaw, 0.01f);
	TestTrue(TEXT("The head turns to the side of a target under it"), Aim(FVector(900.0, 100.0, 0.0)).Yaw > 1.f && Aim(FVector(900.0, -100.0, 0.0)).Yaw < -1.f);
	TestTrue(TEXT("A small step under the head turns it a little"), FMath::Abs(Aim(FVector(890.0, 5.0, 0.0)).Yaw - Aim(FVector(910.0, -5.0, 0.0)).Yaw) < 2.f);

	const FBFBossLookAtLimits Hold = MakeLimits(EBFBossLookAtBeyondLimit::HoldAtLimit);
	const FBFBossLookAtLimits Return = MakeLimits(EBFBossLookAtBeyondLimit::ReturnForward);
	const FBFBossLookAtAngles Inside{ 30.f, -10.f };
	TestEqual(TEXT("Inside the limits passes through"), DesiredAngles(Inside, Hold).Yaw, 30.f);
	TestEqual(TEXT("Pitch down clamps to the down limit"), DesiredAngles({ 0.f, -70.f }, Hold).Pitch, -40.f);
	TestEqual(TEXT("Pitch up clamps to the up limit"), DesiredAngles({ 0.f, 70.f }, Hold).Pitch, 20.f);
	TestEqual(TEXT("Hold keeps the yaw at the limit"), DesiredAngles({ -150.f, 0.f }, Hold).Yaw, -60.f);
	TestEqual(TEXT("Return goes back to forward yaw"), DesiredAngles({ -150.f, 10.f }, Return).Yaw, 0.f);
	TestEqual(TEXT("Return goes back to forward pitch"), DesiredAngles({ -150.f, 10.f }, Return).Pitch, 0.f);
	TestTrue(TEXT("Yaw past the limit is beyond"), IsBeyondYawLimit({ 61.f, 0.f }, Hold));
	TestFalse(TEXT("Yaw at the limit is not beyond"), IsBeyondYawLimit({ 60.f, 0.f }, Hold));

	const FVector Point = AimPoint(FVector(10.f, 0.f, 0.f), { 90.f, 0.f }, 500.f);
	TestTrue(FString::Printf(TEXT("Aim point at yaw 90 lies on +Y (%s)"), *Point.ToCompactString()), Point.Equals(FVector(10.f, 500.f, 0.f), 0.01f));

	TestEqual(TEXT("A step moves speed times time"), StepToward({ 0.f, 0.f }, { 60.f, 0.f }, 90.f, 0.1f).Yaw, 9.f, 0.001f);
	TestEqual(TEXT("A step does not pass the target"), StepToward({ 55.f, 0.f }, { 60.f, 0.f }, 90.f, 0.1f).Yaw, 60.f);
	const FBFBossLookAtAngles Diagonal = StepToward({ 0.f, 0.f }, { 30.f, 40.f }, 100.f, 0.1f);
	TestTrue(FString::Printf(TEXT("Diagonal steps share one speed (%.3f, %.3f)"), Diagonal.Yaw, Diagonal.Pitch), FMath::IsNearlyEqual(Diagonal.Yaw, 6.f, 0.001f) && FMath::IsNearlyEqual(Diagonal.Pitch, 8.f, 0.001f));
	TestEqual(TEXT("Zero time does not move"), StepToward({ 1.f, 2.f }, { 30.f, 40.f }, 100.f, 0.f).Yaw, 1.f);
	TestEqual(TEXT("Rising uses the blend-in time"), BlendSeconds(0.2f, 1.f, 0.3f, 0.8f), 0.3f);
	TestEqual(TEXT("Falling uses the blend-out time"), BlendSeconds(0.8f, 0.f, 0.3f, 0.8f), 0.8f);
	TestEqual(TEXT("Falling with no blend-out uses the blend-in time"), BlendSeconds(0.8f, 0.f, 0.3f, 0.f), 0.3f);

	// The shares do not add up to one, as the asset's need not.
	const float Shares[] = { 1.f, 2.f, 3.f, 4.f };
	const TArray<float> Weights = SequentialWeights(Shares);
	if (TestEqual(TEXT("Every bone of the chain has a weight"), Weights.Num(), static_cast<int32>(UE_ARRAY_COUNT(Shares))))
	{
		float Remaining = 1.f;
		for (int32 Index = 0; Index < Weights.Num(); ++Index)
		{
			const float Part = Remaining * Weights[Index];
			TestEqual(FString::Printf(TEXT("Bone %d takes its share of the whole turn"), Index), Part, Shares[Index] / 10.f, 0.001f);
			Remaining -= Part;
		}
	}

	const FBFBossLookAtNeck Watching = WatchNeck(Shares, 5.f, 0.8f);
	TestTrue(TEXT("Between attacks the neck turns sideways by its shares"), Watching.Sideways == 1.f && Watching.Shares == TArray<float>(MakeArrayView(Shares)));
	TestEqual(TEXT("The lift shows in full at the weight"), Watching.LiftDegrees * 0.8f, 5.f, 0.001f);
	for (const float Tiny : { 0.f, 0.001f, 0.05f })
	{
		TestTrue(FString::Printf(TEXT("The rig never lifts the neck past a right angle (weight %.3f)"), Tiny), WatchNeck(Shares, 5.f, Tiny).LiftDegrees <= 90.f);
	}

	// What the neck does not turn sideways it aims, and the head still aims the whole way.
	for (const float Sideways : { 0.f, 0.5f, 1.f })
	{
		const FBFBossLookAtNeck Neck{ TArray<float>(MakeArrayView(Shares)), Sideways };
		const TArray<float> Aims = AimWeights(Neck);
		const TArray<float> Turns = SidewaysTurns(Neck);
		if (!TestTrue(TEXT("Every bone of the chain aims and turns"), Aims.Num() == Weights.Num() && Turns.Num() == Weights.Num()))
		{
			continue;
		}
		const int32 Head = Weights.Num() - 1;
		for (int32 Index = 0; Index < Head; ++Index)
		{
			TestEqual(FString::Printf(TEXT("Neck bone %d turns its share sideways (%.1f)"), Index, Sideways), Turns[Index], Sideways * Shares[Index] / 10.f, 0.001f);
			TestEqual(FString::Printf(TEXT("Neck bone %d aims with the rest (%.1f)"), Index, Sideways), Aims[Index], (1.f - Sideways) * Weights[Index], 0.001f);
		}
		TestEqual(FString::Printf(TEXT("The head aims all the way (%.1f)"), Sideways), Aims[Head], 1.f);
		TestEqual(FString::Printf(TEXT("The head turns only by its aim (%.1f)"), Sideways), Turns[Head], 0.f);
	}
	return true;
}

bool FBFBossLookAtMotionTest::RunTest(const FString& Parameters)
{
	using namespace BFBossLookAtRules;
	using namespace BFBossLookAtRulesTestData;

	FBFBossLookAtOptions Options;
	Options.bWatching = true;
	TestTrue(TEXT("Nobody to look at turns nothing"), ChooseAim(Options).Source == EBFBossLookAtSource::None);
	Options.TargetPoint = FVector(1.0, 0.0, 0.0);
	TestTrue(TEXT("Between attacks the boss watches"), ChooseAim(Options).Source == EBFBossLookAtSource::Watch);
	Options.bWindowOpen = true;
	Options.WindowAim = EBFBossLookAtAim::KeepPoint;
	Options.KeptPoint = FVector(2.0, 0.0, 0.0);
	TestTrue(TEXT("An attack's window wins over the watch"), ChooseAim(Options).Source == EBFBossLookAtSource::Window);
	TestTrue(TEXT("A window that keeps its point aims there"), ChooseAim(Options).Point == Options.KeptPoint);
	Options.WindowAim = EBFBossLookAtAim::KeepAngles;
	TestTrue(TEXT("A window that keeps its angles stays on without a point"), ChooseAim(Options).Source == EBFBossLookAtSource::Window && !ChooseAim(Options).Point);

	TestFalse(TEXT("A window that keeps its angles sets no pitch of its own"), ChooseAim(Options).Pitch.IsSet());
	Options.WindowAim = EBFBossLookAtAim::FollowSideways;
	Options.KeptPitch = -12.f;
	TestTrue(TEXT("A window that follows sideways aims at the target with the pitch it opened with"), ChooseAim(Options).Point == Options.TargetPoint && ChooseAim(Options).Pitch == Options.KeptPitch);

	// The target walks around behind the boss, from its right to its left, and stays a while on the line behind it.
	const FBFBossLookAtLimits Limits = MakeLimits(EBFBossLookAtBeyondLimit::HoldAtLimit);
	const float Shares[] = { 1.f, 3.f };
	const FBFBossLookAtSteadyPoint Steady{ 0.f, 0.f, 1.f, 0.f, 1.f, 15.f };
	const auto At = [](float Yaw) { return FRotator(0.f, Yaw, 0.f).Vector() * 1000.0; };
	constexpr float Weight = 0.6f;
	FBFBossLookAtMotion Motion;
	int32 Turns = 0;
	float LargestStep = 0.f;
	bool bPassedFront = false;
	for (int32 Frame = 0; Frame < 1200; ++Frame)
	{
		const float Seconds = Frame * TickSeconds;
		// The line behind is reached at 6 s, and left at 10 s.
		const float Around = Seconds < 6.f ? 90.f + 15.f * Seconds : Seconds < 10.f ? 180.f + 2.f * FMath::Sin(20.f * Seconds) : FMath::Min(180.f + 15.f * (Seconds - 10.f), 270.f);
		const FBFBossLookAtMotion Next = Advance(Motion, MakeGoal(WatchAngles(FVector::ZeroVector, At(Around), Motion, Steady, Limits), Weight, Shares, 0.6f), TickSeconds);
		LargestStep = FMath::Max(LargestStep, FMath::Abs(Next.Angles.Yaw - Motion.Angles.Yaw));
		if (Seconds > 6.f && Next.Angles.Yaw < Motion.Angles.Yaw && !bPassedFront)
		{
			Turns += Motion.Angles.Yaw == Limits.YawLimitDegrees ? 1 : 0;
			bPassedFront = FMath::Abs(Next.Angles.Yaw) < 1.f;
		}
		if (Seconds < 10.f && Seconds > 6.f)
		{
			TestEqual(FString::Printf(TEXT("The head stays at its limit while the target is behind (%.2f s)"), Seconds), Next.Angles.Yaw, Limits.YawLimitDegrees);
		}
		Motion = Next;
	}
	TestEqual(TEXT("The head swings over once"), Turns, 1);
	TestTrue(TEXT("The head goes over the front"), bPassedFront);
	TestEqual(TEXT("The head ends at the limit of the other side"), Motion.Angles.Yaw, -Limits.YawLimitDegrees);
	TestTrue(FString::Printf(TEXT("The swing keeps the follow speed (%.3f degrees in a frame)"), LargestStep), LargestStep <= 60.f * TickSeconds + UE_KINDA_SMALL_NUMBER);

	const FBFBossLookAtSteadyPoint Near{ 500.f, 200.f, 400.f, 50.f, 150.f, 10.f };
	const FVector Pivot(900.0, 100.0, 0.0);
	TestEqual(TEXT("A far target is watched from the head"), WatchAngles(Pivot, FVector(1400.0, 300.0, 0.0), {}, Near, Limits).Yaw, AnglesToTarget(Pivot, FVector(1400.0, 300.0, 0.0)).Yaw, 0.001f);
	TestEqual(TEXT("A close target is watched from the steady point"), WatchAngles(Pivot, FVector(600.0, 100.0, 0.0), {}, Near, Limits).Yaw, 45.f, 0.001f);
	TestEqual(TEXT("A target under the head is watched from the steady point"), WatchAngles(Pivot, FVector(900.0, 140.0, 0.0), {}, Near, Limits).Yaw,
		AnglesToTarget(FVector(500.0, 0.0, 0.0), FVector(900.0, 140.0, 0.0)).Yaw, 0.001f);

	// The head and the clip's sway carry the pivot along, so the direction to a target that stands still changes. With the dragon's settings the head
	// finds its side once, wherever the target is, and then only follows the sway.
	const UBFBossWatchSettings* Dragon = LoadObject<UBFBossWatchSettings>(nullptr, TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_LookAt_Watch.DA_Dragon_LookAt_Watch"));
	if (!TestNotNull(TEXT("The dragon's watch settings load"), Dragon))
	{
		return false;
	}
	// The place of the dragon's Head bone while it stands, measured in the game at yaws from -75 to 75.
	const auto PivotAt = [](float Yaw, float Seconds)
	{
		const float Turned = Yaw / 75.f;
		return FVector(1185.0 - 110.0 * Turned * Turned, 320.0 * Turned + 195.0 * FMath::Sin(UE_TWO_PI * Seconds / 6.8f), 0.0);
	};
	const float LimitYaw = Dragon->Limits.YawLimitDegrees;
	// The way from one limit to the other, and some.
	const float SettleSeconds = 2.f * LimitYaw / Dragon->FollowSpeedDegreesPerSecond + 0.5f;
	// A smaller step cannot be seen. Float noise makes steps like that where the head rests.
	constexpr float SmallestVisibleStepDegrees = 0.05f;
	int32 Places = 0;
	int32 Restless = 0;
	int32 Trembling = 0;
	float WidestSwing = 0.f;
	const auto StandAt = [&](const FVector& Target)
	{
		for (const float Start : { -LimitYaw, LimitYaw })
		{
			FBFBossLookAtMotion Turning;
			Turning.Angles.Yaw = Turning.GoalYaw = Start;
			int32 ChangesOfMind = 0;
			int32 TurnsBack = 0;
			float LastStep = 0.f;
			FFloatInterval Swing;
			for (float Seconds = 0.f; Seconds < SettleSeconds + 6.8f; Seconds += TickSeconds)
			{
				FBFBossLookAtGoal Goal = MakeGoal(WatchAngles(PivotAt(Turning.Angles.Yaw, Seconds), Target, Turning, Dragon->GetSteadyPoint(), Dragon->Limits), 1.f, Shares, 0.f);
				Goal.FollowDegreesPerSecond = Dragon->FollowSpeedDegreesPerSecond;
				const FBFBossLookAtMotion Next = Advance(Turning, Goal, TickSeconds);
				const float Step = Next.Angles.Yaw - Turning.Angles.Yaw;
				if (Seconds > SettleSeconds)
				{
					ChangesOfMind += FMath::Abs(Next.GoalYaw - Turning.GoalYaw) > 20.f ? 1 : 0;
					const bool bVisible = FMath::Min(FMath::Abs(Step), FMath::Abs(LastStep)) >= SmallestVisibleStepDegrees;
					TurnsBack += bVisible && Step * LastStep < 0.f ? 1 : 0;
					Swing.Include(Next.Angles.Yaw);
				}
				LastStep = Step;
				Turning = Next;
			}
			++Places;
			Restless += ChangesOfMind > 0 ? 1 : 0;
			// The sway turns the head back twice in its cycle.
			Trembling += TurnsBack > 2 ? 1 : 0;
			WidestSwing = FMath::Max(WidestSwing, Swing.Size());
		}
	};
	for (double Forward = -2000.0; Forward <= 2400.0; Forward += 100.0)
	{
		for (double Right = -1000.0; Right <= 1000.0; Right += 100.0)
		{
			StandAt(FVector(Forward, Right, 0.0));
		}
	}
	const auto StandOnBothSides = [&StandAt](const FFloatInterval& Forwards, const FFloatInterval& Rights, float Spacing)
	{
		for (float Forward = Forwards.Min; Forward <= Forwards.Max; Forward += Spacing)
		{
			for (float Right = Rights.Min; Right <= Rights.Max; Right += Spacing)
			{
				StandAt(FVector(Forward, Right, 0.0));
				StandAt(FVector(Forward, -Right, 0.0));
			}
		}
	};
	// The turned head hangs over a target here. It trembles when the steady point does not take over near the head.
	StandOnBothSides({ 1060.f, 1200.f }, { 300.f, 520.f }, 20.f);
	// Just outside the head's reach. It trembles when the steady point takes over in too short a distance. A spacing of 20 cm misses some of these places.
	StandOnBothSides({ 1100.f, 1180.f }, { 560.f, 760.f }, 10.f);
	TestEqual(FString::Printf(TEXT("Of %d ways to a target that stands still, those where the head keeps going from side to side"), Places), Restless, 0);
	TestEqual(FString::Printf(TEXT("Of %d ways to a target that stands still, those where the head trembles"), Places), Trembling, 0);
	TestTrue(FString::Printf(TEXT("The head follows the clip's sway and no more (%.1f degrees from end to end)"), WidestSwing), WidestSwing < 40.f);

	// A head that has let go keeps no side.
	FBFBossLookAtMotion Forgotten = Motion;
	TestTrue(TEXT("The side holds while the head is there"), WatchAngles(FVector::ZeroVector, At(170.f), Motion, Steady, Limits).Yaw < 0.f);
	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		Forgotten = Advance(Forgotten, MakeGoal({}, 0.f, Shares, 0.f), TickSeconds);
	}
	TestEqual(TEXT("A head that has let go takes the target's own side"), WatchAngles(FVector::ZeroVector, At(170.f), Forgotten, Steady, Limits).Yaw, Limits.YawLimitDegrees);

	// Letting go is faster than the head may turn. The turn runs slower and still ends.
	constexpr float MaxTurn = 100.f;
	FBFBossLookAtMotion Released = Motion;
	FBFBossLookAtGoal LetGo = MakeGoal(Motion.Angles, 0.f, Shares, 0.2f);
	LetGo.MaxTurnDegreesPerSecond = MaxTurn;
	float Fastest = 0.f;
	int32 Frames = 0;
	for (; Frames < 60 && (Frames == 0 || Released.Weight > 0.f); ++Frames)
	{
		const FBFBossLookAtMotion Next = Advance(Released, LetGo, TickSeconds);
		Fastest = FMath::Max(Fastest, Distance(ShownTurn(Next), ShownTurn(Released)) / TickSeconds);
		Released = Next;
	}
	TestTrue(FString::Printf(TEXT("The head never turns faster than its maximum (%.2f degrees a second)"), Fastest), Fastest <= MaxTurn + 0.01f);
	TestTrue(FString::Printf(TEXT("The turn reaches its maximum (%.2f degrees a second)"), Fastest), Fastest > 0.95f * MaxTurn);
	TestTrue(FString::Printf(TEXT("The head has let go after %d frames"), Frames), Released.Weight == 0.f && Frames < 60);

	// An attack's window takes over from the watch with other shares, full weight and a neck that aims.
	const float WindowShares[] = { 0.f, 1.f };
	constexpr float Lift = 5.f;
	FBFBossLookAtMotion Taken = Motion;
	Taken.Neck.Sideways = Taken.ToNeck.Sideways = 1.f;
	Taken.Neck.LiftDegrees = Taken.ToNeck.LiftDegrees = Lift;
	float WeightStep = 0.f;
	float ShareStep = 0.f;
	float SidewaysStep = 0.f;
	float LiftStep = 0.f;
	for (int32 Frame = 0; Frame < 31; ++Frame)
	{
		const FBFBossLookAtMotion Next = Advance(Taken, MakeGoal(Motion.Angles, 1.f, WindowShares, 0.5f), TickSeconds);
		WeightStep = FMath::Max(WeightStep, FMath::Abs(Next.Weight - Taken.Weight));
		ShareStep = FMath::Max(ShareStep, FMath::Abs(Next.Neck.Shares[0] - Taken.Neck.Shares[0]));
		SidewaysStep = FMath::Max(SidewaysStep, FMath::Abs(Next.Neck.Sideways - Taken.Neck.Sideways));
		LiftStep = FMath::Max(LiftStep, FMath::Abs(Next.Neck.LiftDegrees - Taken.Neck.LiftDegrees));
		Taken = Next;
	}
	TestTrue(FString::Printf(TEXT("The weight goes over without a jump (%.3f in a frame)"), WeightStep), WeightStep < 0.05f);
	TestTrue(FString::Printf(TEXT("The shares go over without a jump (%.3f in a frame)"), ShareStep), ShareStep < 0.1f);
	TestTrue(FString::Printf(TEXT("The neck goes over to its aim without a jump (%.3f in a frame)"), SidewaysStep), SidewaysStep > 0.f && SidewaysStep < 0.1f);
	TestTrue(FString::Printf(TEXT("The neck comes down without a jump (%.3f degrees in a frame)"), LiftStep), LiftStep > 0.f && LiftStep < 0.1f * Lift);
	TestTrue(TEXT("The window has its weight and its neck"), Taken.Weight == 1.f && Taken.Neck == FBFBossLookAtNeck{ { WindowShares[0], WindowShares[1] } });

	// The next window of the attack lifts the neck while the head goes on to its goal.
	FBFBossLookAtGoal Straight = MakeGoal({ Motion.Angles.Yaw + 30.f, Motion.Angles.Pitch }, 1.f, WindowShares, 0.5f);
	FBFBossLookAtGoal Lifting = Straight;
	Lifting.Neck.LiftDegrees = Lift;
	FBFBossLookAtMotion Unlifted = Taken;
	float Rise = 0.f;
	for (int32 Frame = 0; Frame < 31; ++Frame)
	{
		const FBFBossLookAtMotion Next = Advance(Taken, Lifting, TickSeconds);
		Unlifted = Advance(Unlifted, Straight, TickSeconds);
		Rise = FMath::Max(Rise, FMath::Abs(Next.Neck.LiftDegrees - Taken.Neck.LiftDegrees));
		Taken = Next;
	}
	TestTrue(FString::Printf(TEXT("The neck goes up without a jump (%.3f degrees in a frame)"), Rise), Rise > 0.f && Rise < 0.1f * Lift);
	TestTrue(TEXT("The neck has the window's lift"), Taken.Neck == Lifting.Neck);
	TestTrue(TEXT("The lift changes neither the head's angles nor its weight"), Taken.Weight == 1.f && Distance(Taken.Angles, Unlifted.Angles) == 0.f);

	// The watch's maximum speed holds until the window's blend ends. After that, and for a head that shows nothing, the window has its own speed.
	constexpr float WindowFollow = 400.f;
	FBFBossLookAtGoal Window = MakeGoal({ -Motion.Angles.Yaw, 0.f }, 1.f, WindowShares, 0.2f);
	Window.FollowDegreesPerSecond = WindowFollow;
	FBFBossLookAtGoal Watch = MakeGoal(Motion.Angles, Weight, Shares, 0.6f);
	Watch.MaxTurnDegreesPerSecond = MaxTurn;
	const auto FastestInWindow = [&Window](FBFBossLookAtMotion& Moving, int32 MaxFrames)
	{
		float FastestTurn = 0.f;
		for (int32 Frame = 0; Frame < MaxFrames && (Frame == 0 || Moving.Progress < 1.f); ++Frame)
		{
			const FBFBossLookAtMotion Next = Advance(Moving, Window, TickSeconds);
			FastestTurn = FMath::Max(FastestTurn, Distance(ShownTurn(Next), ShownTurn(Moving)) / TickSeconds);
			Moving = Next;
		}
		return FastestTurn;
	};
	FBFBossLookAtMotion HandedOver = Advance(Motion, Watch, TickSeconds);
	const float HandoverSpeed = FastestInWindow(HandedOver, 300);
	TestTrue(FString::Printf(TEXT("A window that takes over from the watch keeps the watch's maximum (%.2f degrees a second)"), HandoverSpeed), HandoverSpeed <= MaxTurn + 0.01f);
	TestTrue(TEXT("The window's blend ends"), HandedOver.Progress == 1.f && HandedOver.Weight == 1.f);
	Window.Angles.Yaw = -Window.Angles.Yaw;
	const float OwnSpeed = FastestInWindow(HandedOver, 1);
	TestTrue(FString::Printf(TEXT("After its blend the window has its own speed (%.2f degrees a second)"), OwnSpeed), OwnSpeed > 0.95f * WindowFollow);
	FBFBossLookAtMotion Nothing = Advance(Released, LetGo, TickSeconds);
	const float FreshSpeed = FastestInWindow(Nothing, 300);
	TestTrue(FString::Printf(TEXT("A window that starts from the clip has its own speed (%.2f degrees a second)"), FreshSpeed), FreshSpeed > 1.5f * MaxTurn);
	return true;
}

bool FBFBossLookAtInAttackTest::RunTest(const FString& Parameters)
{
	using namespace BFBossLookAtRules;

	constexpr float FollowThroughEnd = 2.f;
	TestFalse(TEXT("An attack that keeps the head on the clip does not watch"), WatchesInAttack(false, FollowThroughEnd + 1.f, FollowThroughEnd));
	TestFalse(TEXT("Nor does it once its montage is gone"), WatchesInAttack(false, {}, FollowThroughEnd));
	TestFalse(TEXT("The boss does not watch before the follow-through has ended"), WatchesInAttack(true, FollowThroughEnd - 0.01f, FollowThroughEnd));
	TestTrue(TEXT("The boss watches from the end of the follow-through"), WatchesInAttack(true, FollowThroughEnd, FollowThroughEnd));
	TestTrue(TEXT("The boss still watches once the montage is gone"), WatchesInAttack(true, {}, FollowThroughEnd));
	return true;
}

bool FBFBossLookAtEasedFollowTest::RunTest(const FString& Parameters)
{
	using namespace BFBossLookAtRules;
	using namespace BFBossLookAtRulesTestData;

	const float Shares[] = { 1.f };
	constexpr float MaxSpeed = 60.f;
	constexpr float EaseSeconds = 0.5f;
	constexpr float Tolerance = 0.01f;
	FBFBossLookAtMotion Motion;
	float Fastest = 0.f;
	float SharpestChange = 0.f;
	const auto Follow = [&](const FBFBossLookAtAngles& Goal, float Seconds)
	{
		FBFBossLookAtGoal Eased = MakeGoal(Goal, 1.f, Shares, 0.f);
		Eased.FollowEaseSeconds = EaseSeconds;
		float Passed = 0.f;
		const float Side = FMath::Sign(Goal.Yaw - Motion.Angles.Yaw);
		for (int32 Frame = 0; Frame < FMath::RoundToInt32(Seconds / TickSeconds); ++Frame)
		{
			const FBFBossLookAtMotion Next = Advance(Motion, Eased, TickSeconds);
			Fastest = FMath::Max(Fastest, Distance(Next.Angles, Motion.Angles) / TickSeconds);
			SharpestChange = FMath::Max(SharpestChange, Distance(Next.Speed, Motion.Speed) / TickSeconds);
			Motion = Next;
			Passed = FMath::Max(Passed, (Motion.Angles.Yaw - Goal.Yaw) * Side);
		}
		return Passed;
	};

	const float Passed = Follow({ 90.f, 20.f }, 3.f);
	TestTrue(FString::Printf(TEXT("The head arrives (%.3f, %.3f)"), Motion.Angles.Yaw, Motion.Angles.Pitch), Distance(Motion.Angles, { 90.f, 20.f }) <= Tolerance);
	TestTrue(FString::Printf(TEXT("The head stops on its goal without going past it (%.4f degrees)"), Passed), Passed <= Tolerance);

	// The goal goes over to the other side while the head is at its full speed.
	Follow({ -90.f, 0.f }, 1.f);
	TestEqual(TEXT("The head goes at its full speed"), Distance(Motion.Speed, {}), MaxSpeed, Tolerance);
	Follow({ 90.f, 0.f }, 1.f);
	TestTrue(TEXT("The head has turned back"), Motion.Speed.Yaw > 0.f);

	// A look-at that keeps its angles or lets go asks for the angles the head has.
	const float From = Motion.Angles.Yaw;
	for (float Seconds = 0.f; Seconds < EaseSeconds + 2.f * TickSeconds; Seconds += TickSeconds)
	{
		Follow(Motion.Angles, TickSeconds);
	}
	TestEqual(TEXT("The head comes to a stop"), Distance(Motion.Speed, {}), 0.f, Tolerance);
	TestTrue(FString::Printf(TEXT("The head runs on a little before it stops (%.2f degrees)"), Motion.Angles.Yaw - From), Motion.Angles.Yaw - From > 0.2f * MaxSpeed * EaseSeconds);

	TestTrue(FString::Printf(TEXT("The head never passes the follow speed (%.3f degrees a second)"), Fastest), Fastest <= MaxSpeed + Tolerance);
	TestTrue(FString::Printf(TEXT("The speed changes over the ease time (%.2f degrees a second squared)"), SharpestChange), SharpestChange <= MaxSpeed / EaseSeconds + 0.1f);
	return true;
}

#endif
