#include "Boss/BFBossPatternRules.h"

namespace BFBossPatternRules
{
	bool IsInRange(const FBFBossPatternRule& Rule, float Distance, float SignedYaw)
	{
		const float Angle = FMath::Abs(SignedYaw);
		return Distance >= Rule.MinDistance && Distance <= Rule.MaxDistance && Angle >= Rule.MinAngle && Angle <= Rule.MaxAngle;
	}

	bool IsReady(const FBFBossPatternRule& Rule, double LastUsedTime, double Now)
	{
		return Now - LastUsedTime >= Rule.Cooldown;
	}

	bool HasDwelled(const FBFBossPatternRule& Rule, float DwellSeconds)
	{
		return DwellSeconds >= Rule.MinDwell;
	}

	float AdvanceDwell(float DwellSeconds, bool bInRange, float DeltaSeconds)
	{
		return bInRange ? DwellSeconds + FMath::Max(DeltaSeconds, 0.f) : 0.f;
	}

	FString FindRejection(TConstArrayView<FBFBossPatternRule> Rules, const FBFBossPatternContext& Context, int32 Index)
	{
		const FBFBossPatternRule& Rule = Rules[Index];
		const double LastUsed = Context.LastUsedTimes.IsValidIndex(Index) ? Context.LastUsedTimes[Index] : -UE_BIG_NUMBER;
		const float Dwell = Context.DwellSeconds.IsValidIndex(Index) ? Context.DwellSeconds[Index] : 0.f;
		if (!IsInRange(Rule, Context.Distance, Context.SignedYaw))
		{
			return FString::Printf(TEXT("out_of_range(%.0f-%.0fcm %.0f-%.0fdeg)"), Rule.MinDistance, Rule.MaxDistance, Rule.MinAngle, Rule.MaxAngle);
		}
		if (!HasDwelled(Rule, Dwell))
		{
			return FString::Printf(TEXT("dwell_short(%.2f/%.2fs)"), Dwell, Rule.MinDwell);
		}
		if (!IsReady(Rule, LastUsed, Context.Now))
		{
			return FString::Printf(TEXT("cooldown(%.2fs left)"), Rule.Cooldown - (Context.Now - LastUsed));
		}
		if (Rule.Weight * Rule.TargetTagMultiplier <= 0.f)
		{
			return TEXT("zero_weight");
		}
		return FString();
	}

	FBFBossPatternChoice SelectPattern(TConstArrayView<FBFBossPatternRule> Rules, const FBFBossPatternContext& Context, FRandomStream& Random)
	{
		FBFBossPatternChoice Choice;
		Choice.Reason = FString::Printf(TEXT("distance=%.0f yaw=%.1f"), Context.Distance, Context.SignedYaw);
		TArray<int32> Candidates;
		TArray<float> Weights;
		float Total = 0.f;
		for (int32 Index = 0; Index < Rules.Num(); ++Index)
		{
			const FBFBossPatternRule& Rule = Rules[Index];
			const FString Rejection = FindRejection(Rules, Context, Index);
			if (!Rejection.IsEmpty())
			{
				Choice.Reason += FString::Printf(TEXT(" | %s %s"), *Rule.Name.ToString(), *Rejection);
				continue;
			}
			const float Weight = Rule.Weight * Rule.TargetTagMultiplier;
			const float Dwell = Context.DwellSeconds.IsValidIndex(Index) ? Context.DwellSeconds[Index] : 0.f;
			Candidates.Add(Index);
			Weights.Add(Weight);
			Total += Weight;
			Choice.Reason += FString::Printf(TEXT(" | %s candidate(weight=%.2f dwell=%.2f)"), *Rule.Name.ToString(), Weight, Dwell);
		}
		if (Candidates.IsEmpty())
		{
			Choice.Reason += TEXT(" | none");
			return Choice;
		}
		const float Roll = Random.FRandRange(0.f, Total);
		float Sum = 0.f;
		for (int32 Candidate = 0; Candidate < Candidates.Num(); ++Candidate)
		{
			Sum += Weights[Candidate];
			if (Roll < Sum || Candidate == Candidates.Num() - 1)
			{
				Choice.Index = Candidates[Candidate];
				break;
			}
		}
		Choice.Reason += FString::Printf(TEXT(" | roll=%.3f/%.3f -> %s"), Roll, Total, *Rules[Choice.Index].Name.ToString());
		return Choice;
	}

	float RollRecoverSeconds(float MinSeconds, float MaxSeconds, FRandomStream& Random)
	{
		return Random.FRandRange(FMath::Min(MinSeconds, MaxSeconds), FMath::Max(MinSeconds, MaxSeconds));
	}

	bool RollOptionalLink(float Chance, FRandomStream& Random)
	{
		return Chance > 0.f && Random.FRand() < Chance;
	}

	bool HasEligiblePattern(TConstArrayView<FBFBossPatternRule> Rules, const FBFBossPatternContext& Context)
	{
		for (int32 Index = 0; Index < Rules.Num(); ++Index)
		{
			if (FindRejection(Rules, Context, Index).IsEmpty())
			{
				return true;
			}
		}
		return false;
	}
}
