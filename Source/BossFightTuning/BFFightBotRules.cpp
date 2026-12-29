#include "BFFightBotRules.h"

#include "Math/RandomStream.h"

namespace
{
	constexpr float SwordReach = 100.f;
	// A locked-on attack goes toward the boss's back and misses a foot beside the player. Without lock-on it goes where the stick points.
	constexpr float LockOffDistance = 400.f;
	constexpr float LockOnDistance = 800.f;
	constexpr float PlaceTolerance = 40.f;
	constexpr float FullTiltDegrees = 45.f;
	constexpr float TiltPerSecond = 6.f;
	constexpr float SprintDistance = 700.f;
	constexpr float DodgeDistance = 600.f;

	// From the boss: how far, and the yaw off its front, plus to its right. They follow the ranges of the patterns in ST_Dragon.
	struct FAwayPlace
	{
		float Distance;
		float Yaw;
		// On the side where the bot is, because the boss turns to it before it gets around.
		bool bEitherSide;
	};
	constexpr FAwayPlace AwayPlaces[] = { { 2900.f, 0.f, false }, { 1900.f, 52.f, false }, { 850.f, 105.f, true } };

	constexpr float DrinkDistance = 1200.f;
	constexpr float LeastStaminaShare = 0.2f;
	constexpr float SprintStaminaShare = 0.5f;
	// It goes away only when it has struck the boss lately: the way there and back is a long time without a hit.
	constexpr double LatelySeconds = 15.0;
	constexpr double AttackPressSeconds = 0.2;
	constexpr double SidestepSeconds = 0.3;
	constexpr double GuardSeconds = 1.0;
	constexpr double DrinkPauseSeconds = 30.0;
	constexpr double AwaySeconds = 12.0;

	FVector2D MoveTo(const FVector2D& Place)
	{
		return Place.Size() > PlaceTolerance ? Place.GetSafeNormal() : FVector2D::ZeroVector;
	}
}

bool BFFightBotRules::CanAct(float OpeningDarkness, EBFIntroPhase IntroPhase, double Now, TOptional<double>& ClearSince)
{
	if (OpeningDarkness > 0.f || BFIntroRules::IsRunning(IntroPhase))
	{
		ClearSince.Reset();
		return false;
	}
	if (!ClearSince)
	{
		ClearSince = Now;
	}
	return Now - *ClearSince >= ActAfterClearSeconds;
}

FBFFightBotAction BFFightBotRules::Decide(const FBFFightBotView& View, FBFFightBotPlan& Plan, FRandomStream& Random)
{
	const bool bSprinted = Plan.bSprints;
	const auto GoTo = [&View, &Plan](FBFFightBotAction& Action, const FVector2D& Place)
	{
		Action.Move = MoveTo(Place);
		Plan.bSprints = Place.Size() > SprintDistance && View.StaminaShare >= (Plan.bSprints ? LeastStaminaShare : SprintStaminaShare);
		Action.bSprint = Plan.bSprints;
	};

	if (View.Seconds >= Plan.SpacingUntil && (Plan.Spacing == EBFFightBotSpacing::Away || View.SecondsSinceHit <= LatelySeconds))
	{
		const bool bToMelee = Plan.Spacing == EBFFightBotSpacing::Away;
		Plan.NextPlace += bToMelee ? 1 : 0;
		Plan.Spacing = bToMelee ? EBFFightBotSpacing::Melee : EBFFightBotSpacing::Away;
		Plan.SpacingUntil = View.Seconds + (bToMelee ? Random.FRandRange(20.f, 30.f) : AwaySeconds);
	}

	FBFFightBotAction Action;
	if (Plan.Spacing == EBFFightBotSpacing::Away)
	{
		Plan.bLocksOn = true;
		Action.bLockOn = true;
		const FAwayPlace& Place = AwayPlaces[Plan.NextPlace % UE_ARRAY_COUNT(AwayPlaces)];
		const bool bOnLeft = FVector2D::CrossProduct(View.BossForward, -View.ToBoss) < 0.0;
		const float Yaw = Place.bEitherSide && bOnLeft ? -Place.Yaw : Place.Yaw;
		GoTo(Action, View.ToBoss + View.BossForward.GetRotated(Yaw) * Place.Distance);
		if (!View.bMortal && View.ToBoss.Size() > DrinkDistance && View.Seconds >= Plan.NextFlask)
		{
			Action.bFlask = true;
			Plan.NextFlask = View.Seconds + DrinkPauseSeconds;
		}
		return Action;
	}

	const FVector2D Part = FVector2D(FMath::Cos(FMath::DegreesToRadians(View.PartYaw)), FMath::Sin(FMath::DegreesToRadians(View.PartYaw))) * View.PartDistance;
	GoTo(Action, Part);
	Action.Move = Part.GetSafeNormal();
	Plan.bLocksOn = View.PartDistance > (Plan.bLocksOn ? LockOffDistance : LockOnDistance);
	Action.bLockOn = Plan.bLocksOn;
	const bool bInReach = View.PartDistance <= SwordReach && !View.bLockedOn;
	if (!View.bMortal && View.bBossAttacks && View.PartDistance <= DodgeDistance)
	{
		// The button of the sprint has to come up before the same button dodges.
		if (View.Seconds >= Plan.NextDodge && !bSprinted)
		{
			Action.bDodge = true;
			Plan.NextDodge = View.Seconds + Random.FRandRange(5.f, 10.f);
			Plan.SidestepUntil = View.Seconds + SidestepSeconds;
			Plan.Side = Random.FRand() < 0.5f ? -1.f : 1.f;
			Plan.GuardUntil = 0.0;
			Plan.bSprints = false;
			Action.bSprint = false;
		}
		else if (View.Seconds >= Plan.NextGuard)
		{
			Plan.GuardUntil = View.Seconds + GuardSeconds;
			Plan.NextGuard = View.Seconds + Random.FRandRange(12.f, 24.f);
		}
	}
	if (View.Seconds < Plan.SidestepUntil)
	{
		Action.Move = FVector2D(0.0, Plan.Side);
	}
	Action.bGuard = View.Seconds < Plan.GuardUntil;
	if (bInReach && !Action.bDodge && !Action.bGuard && !View.bHoldsAttacks && View.StaminaShare >= LeastStaminaShare && View.Seconds >= Plan.NextAttack)
	{
		Action.bAttack = true;
		Plan.NextAttack = View.Seconds + AttackPressSeconds;
	}
	return Action;
}

float BFFightBotRules::StepLookStick(float Tilt, float YawOff, float DeltaSeconds)
{
	return FMath::FInterpConstantTo(Tilt, FMath::Clamp(YawOff / FullTiltDegrees, -1.f, 1.f), DeltaSeconds, TiltPerSecond);
}

EBFFightBotStall BFFightBotRules::FindStall(double SecondsSinceBossHPFell, double FightSeconds)
{
	if (FightSeconds > LongestFightSeconds)
	{
		return EBFFightBotStall::FightTooLong;
	}
	return SecondsSinceBossHPFell >= BossHPStandsSeconds ? EBFFightBotStall::BossHPStands : EBFFightBotStall::None;
}

bool BFFightBotRules::IsMortalFight(int32 Fight, int32 NumFights, bool bHasLost)
{
	return NumFights > 1 && !bHasLost && Fight >= (NumFights - 1) / 2;
}

float BFFightBotRules::GetOnePercentLow(TArray<float> FrameMs)
{
	if (FrameMs.IsEmpty())
	{
		return 0.f;
	}
	FrameMs.Sort(TGreater<float>());
	const int32 Slowest = FMath::DivideAndRoundUp(FrameMs.Num(), 100);
	double Sum = 0.0;
	for (int32 Index = 0; Index < Slowest; ++Index)
	{
		Sum += FrameMs[Index];
	}
	return static_cast<float>(1000.0 * Slowest / Sum);
}
