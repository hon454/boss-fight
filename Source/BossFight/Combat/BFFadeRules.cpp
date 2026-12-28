#include "Combat/BFFadeRules.h"

float BFFadeRules::Evaluate(const FBFFade& Fade, float Seconds)
{
	return IsDone(Fade, Seconds) ? Fade.To : FMath::Lerp(Fade.From, Fade.To, FMath::Max(Fade.Elapsed, 0.f) / Seconds);
}

bool BFFadeRules::IsDone(const FBFFade& Fade, float Seconds)
{
	return Seconds <= 0.f || Fade.Elapsed >= Seconds || Fade.From == Fade.To;
}

FBFFade BFFadeRules::Redirect(const FBFFade& Fade, float To, float Seconds)
{
	return Fade.To == To ? Fade : FBFFade{ Evaluate(Fade, Seconds), To, 0.f };
}
