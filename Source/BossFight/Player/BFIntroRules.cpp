#include "Player/BFIntroRules.h"

#include "Boss/BFBossIntroSettings.h"

EBFIntroStart BFIntroRules::DecideStart(const FBFIntroStartQuery& Query)
{
	if (Query.bBossDead)
	{
		return EBFIntroStart::Cancel;
	}
	if (!Query.bBossDormant || (!Query.bBossDamaged && Query.Distance > Query.AwakenDistance))
	{
		return EBFIntroStart::None;
	}
	if (Query.bPlayerDead)
	{
		return EBFIntroStart::WakeOnly;
	}
	return Query.bBossDamaged ? EBFIntroStart::FromWake : EBFIntroStart::FromSleep;
}

bool BFIntroRules::IsRunning(EBFIntroPhase Phase)
{
	return Phase != EBFIntroPhase::Waiting && Phase != EBFIntroPhase::Done;
}

bool BFIntroRules::HoldsTheFight(EBFIntroPhase Phase)
{
	return IsRunning(Phase) && Phase != EBFIntroPhase::FadingIn;
}

bool BFIntroRules::CanSkip(EBFIntroPhase Phase)
{
	return Phase == EBFIntroPhase::FadingOut || Phase == EBFIntroPhase::Playing;
}

bool BFIntroRules::IsDark(EBFIntroPhase Phase)
{
	return HoldsTheFight(Phase) && Phase != EBFIntroPhase::Playing;
}

float BFIntroRules::AdvanceDarkness(float Darkness, EBFIntroPhase Phase, float DeltaSeconds, float FadeSeconds)
{
	const float Target = IsDark(Phase) ? 1.f : 0.f;
	return FadeSeconds > 0.f ? FMath::FInterpConstantTo(Darkness, Target, FMath::Max(DeltaSeconds, 0.f), 1.f / FadeSeconds) : Target;
}

bool BFIntroRules::ShouldEnd(float TakeSeconds, float TakeLength, float FadeSeconds)
{
	return TakeSeconds >= TakeLength - FadeSeconds;
}

bool BFIntroRules::ShouldReveal(float BlackSeconds, float MinBlackSeconds, float MaxBlackSeconds, bool bBossReady)
{
	return BlackSeconds >= (bBossReady ? MinBlackSeconds : FMath::Max(MinBlackSeconds, MaxBlackSeconds));
}

float BFIntroRules::EyesOpenAlpha(float SecondsSinceOpening, float OpenSeconds)
{
	return OpenSeconds > 0.f ? FMath::Clamp(SecondsSinceOpening / OpenSeconds, 0.f, 1.f) : (SecondsSinceOpening >= 0.f ? 1.f : 0.f);
}

FRotator BFIntroRules::EyeLook(TConstArrayView<FBFIntroEyeLook> Looks, float SecondsSinceOpening, float DartSeconds)
{
	FRotator Rotation = FRotator::ZeroRotator;
	for (const FBFIntroEyeLook& Look : Looks)
	{
		const float Since = SecondsSinceOpening - Look.Seconds;
		const float Share = DartSeconds > 0.f ? FMath::SmoothStep(0.f, DartSeconds, Since) : (Since >= 0.f ? 1.f : 0.f);
		Rotation += (Look.Rotation - Rotation) * Share;
	}
	return Rotation;
}

float BFIntroRules::SleepSecondsLeft(float SecondsToWake, float OpeningToWake, float LeftAtOpening)
{
	if (LeftAtOpening <= 0.f || OpeningToWake <= 0.f)
	{
		return SecondsToWake;
	}
	return SecondsToWake > OpeningToWake ? LeftAtOpening + SecondsToWake - OpeningToWake : LeftAtOpening * SecondsToWake / OpeningToWake;
}

float BFIntroRules::SleepPlayRate(float OpeningToWake, float LeftAtOpening)
{
	return LeftAtOpening > 0.f && OpeningToWake > 0.f ? LeftAtOpening / OpeningToWake : 1.f;
}

float BFIntroRules::AwakenSeconds(float SecondsSinceWake, float SlowSeconds, float SlowRate)
{
	const float Slow = FMath::Min(SecondsSinceWake, SlowSeconds);
	return FMath::Max(Slow * SlowRate + SecondsSinceWake - Slow, 0.f);
}

float BFIntroRules::ResumeAwakenFrom(float ResumeSeconds, float BlackSeconds, float MinBlackSeconds)
{
	return FMath::Max(ResumeSeconds - FMath::Max(MinBlackSeconds - BlackSeconds, 0.f), 0.f);
}
