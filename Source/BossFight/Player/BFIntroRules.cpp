#include "Player/BFIntroRules.h"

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

float BFIntroRules::AdvanceDarkness(float Darkness, EBFIntroPhase Phase, float DeltaSeconds, float FadeSeconds)
{
	const float Target = HoldsTheFight(Phase) && Phase != EBFIntroPhase::Playing ? 1.f : 0.f;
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
