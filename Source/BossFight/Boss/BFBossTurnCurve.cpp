#include "Boss/BFBossTurnCurve.h"

namespace
{
	constexpr float SampleSeconds = 1.f / 240.f;

	float AreaUnder(const FRichCurve& Curve, const FFloatInterval& Interval)
	{
		const int32 Steps = FMath::Max(FMath::CeilToInt32(Interval.Size() / SampleSeconds), 1);
		const float StepSeconds = Interval.Size() / Steps;
		float Area = 0.f;
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			Area += FMath::Max(Curve.Eval(Interval.Min + (Step + 0.5f) * StepSeconds), 0.f) * StepSeconds;
		}
		return Area;
	}
}

FBFBossTurnCurve::FBFBossTurnCurve(const FRichCurve& InCurve, float Start, float Lock, const FFloatInterval& Skipped)
	: Curve(InCurve)
{
	if (Curve.IsEmpty())
	{
		return;
	}
	const bool bSkips = Skipped.Size() > 0.f && Skipped.Min < Lock && Skipped.Max > Start;
	for (const FFloatInterval& Part : { FFloatInterval(Start, bSkips ? FMath::Min(Skipped.Min, Lock) : Lock), FFloatInterval(bSkips ? FMath::Max(Skipped.Max, Start) : Lock, Lock) })
	{
		if (Part.Size() > 0.f)
		{
			Played.Add(Part);
			PlayedSeconds += Part.Size();
			PlayedArea += AreaUnder(Curve, Part);
		}
	}
}

float FBFBossTurnCurve::GetScale(float Position, float Step) const
{
	return IsSet() && Step > 0.f ? AreaFrom(Position, Step) / Step * PlayedSeconds / PlayedArea : 0.f;
}

float FBFBossTurnCurve::AreaFrom(float Position, float Step) const
{
	float Area = 0.f;
	for (const FFloatInterval& Part : Played)
	{
		if (Position >= Part.Max || Step <= 0.f)
		{
			continue;
		}
		const float From = FMath::Max(Position, Part.Min);
		const float Seconds = FMath::Min(Part.Max - From, Step);
		Area += AreaUnder(Curve, FFloatInterval(From, From + Seconds));
		Step -= Seconds;
	}
	return Area;
}
