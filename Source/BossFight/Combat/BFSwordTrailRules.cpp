#include "Combat/BFSwordTrailRules.h"

namespace
{
	FVector CatmullRom(const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3, float T)
	{
		const float T2 = T * T;
		const float T3 = T2 * T;
		return 0.5f * ((2.f * P1) + (P2 - P0) * T + (2.f * P0 - 5.f * P1 + 4.f * P2 - P3) * T2 + (3.f * P1 - P0 - 3.f * P2 + P3) * T3);
	}

	float AngleDegrees(const FBFSwordTrailSample& A, const FBFSwordTrailSample& B)
	{
		const FVector DirA = (A.Tip - A.Hilt).GetSafeNormal();
		const FVector DirB = (B.Tip - B.Hilt).GetSafeNormal();
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(DirA, DirB), -1.f, 1.f)));
	}

	constexpr int32 MaxSteps = 64;

	double LongestStep(TConstArrayView<FBFSwordTrailSample> Samples, int32 Index, int32 Steps)
	{
		double Longest = 0.0;
		FBFSwordTrailPoint From = BFSwordTrailRules::Interpolate(Samples, Index, 0.f, 0.0);
		for (int32 Step = 1; Step <= Steps; ++Step)
		{
			const FBFSwordTrailPoint To = BFSwordTrailRules::Interpolate(Samples, Index, static_cast<float>(Step) / Steps, 0.0);
			Longest = FMath::Max3(Longest, FVector::Dist(From.Hilt, To.Hilt), FVector::Dist(From.Tip, To.Tip));
			From = To;
		}
		return Longest;
	}

	// The curve does not run at an even pace between two samples, so the split is checked and made finer until it fits.
	int32 SplitByDistance(TConstArrayView<FBFSwordTrailSample> Samples, int32 Index, int32 Steps, float MaxStepDistance)
	{
		while (Steps < MaxSteps)
		{
			const double Longest = LongestStep(Samples, Index, Steps);
			if (Longest <= MaxStepDistance)
			{
				break;
			}
			Steps = FMath::Clamp(FMath::CeilToInt(Steps * Longest / MaxStepDistance), Steps + 1, MaxSteps);
		}
		return Steps;
	}
}

FBFSwordTrailPoint BFSwordTrailRules::Interpolate(TConstArrayView<FBFSwordTrailSample> Samples, int32 Index, float Alpha, double Now)
{
	const FBFSwordTrailSample& S1 = Samples[Index];
	const FBFSwordTrailSample& S2 = Samples[FMath::Min(Index + 1, Samples.Num() - 1)];
	// Past either end the curve continues straight: the missing neighbour is the next one mirrored through the end sample.
	const bool bHasS0 = Index > 0;
	const bool bHasS3 = Index + 2 < Samples.Num();
	const FVector Hilt0 = bHasS0 ? Samples[Index - 1].Hilt : 2.f * S1.Hilt - S2.Hilt;
	const FVector Tip0 = bHasS0 ? Samples[Index - 1].Tip : 2.f * S1.Tip - S2.Tip;
	const FVector Hilt3 = bHasS3 ? Samples[Index + 2].Hilt : 2.f * S2.Hilt - S1.Hilt;
	const FVector Tip3 = bHasS3 ? Samples[Index + 2].Tip : 2.f * S2.Tip - S1.Tip;

	FBFSwordTrailPoint Point;
	Point.Hilt = CatmullRom(Hilt0, S1.Hilt, S2.Hilt, Hilt3, Alpha);
	const FVector CurveTip = CatmullRom(Tip0, S1.Tip, S2.Tip, Tip3, Alpha);
	const float Length = FMath::Lerp((S1.Tip - S1.Hilt).Size(), (S2.Tip - S2.Hilt).Size(), Alpha);
	const FVector Direction = (CurveTip - Point.Hilt).GetSafeNormal();
	Point.Tip = Direction.IsZero() ? FMath::Lerp(S1.Tip, S2.Tip, Alpha) : Point.Hilt + Direction * Length;
	Point.Age = static_cast<float>(Now - FMath::Lerp(S1.Time, S2.Time, static_cast<double>(Alpha)));
	return Point;
}

TArray<FBFSwordTrailPoint> BFSwordTrailRules::BuildPoints(TConstArrayView<FBFSwordTrailSample> Samples, double Now, float Lifetime, float MaxStepDegrees, float MaxStepDistance)
{
	TArray<FBFSwordTrailPoint> Points;
	if (Samples.IsEmpty() || Lifetime <= 0.f)
	{
		return Points;
	}

	const float StepDegrees = FMath::Max(MaxStepDegrees, 0.1f);
	auto Add = [&Points, Lifetime](const FBFSwordTrailPoint& Point)
	{
		if (Point.Age <= Lifetime)
		{
			Points.Add(Point);
			return true;
		}
		if (!Points.IsEmpty())
		{
			const FBFSwordTrailPoint& Last = Points.Last();
			const float Alpha = (Lifetime - Last.Age) / FMath::Max(Point.Age - Last.Age, UE_KINDA_SMALL_NUMBER);
			Points.Add({FMath::Lerp(Last.Hilt, Point.Hilt, Alpha), FMath::Lerp(Last.Tip, Point.Tip, Alpha), Lifetime});
		}
		return false;
	};

	const FBFSwordTrailSample& Newest = Samples.Last();
	if (!Add({Newest.Hilt, Newest.Tip, static_cast<float>(Now - Newest.Time)}))
	{
		return Points;
	}
	for (int32 Index = Samples.Num() - 2; Index >= 0; --Index)
	{
		int32 Steps = FMath::Clamp(FMath::CeilToInt(AngleDegrees(Samples[Index], Samples[Index + 1]) / StepDegrees - 1e-3f), 1, MaxSteps);
		if (MaxStepDistance > 0.f)
		{
			Steps = SplitByDistance(Samples, Index, Steps, MaxStepDistance);
		}
		for (int32 Step = Steps - 1; Step >= 0; --Step)
		{
			if (!Add(Interpolate(Samples, Index, static_cast<float>(Step) / Steps, Now)))
			{
				return Points;
			}
		}
	}
	return Points;
}
