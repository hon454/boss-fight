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
			const double LastUsed = Context.LastUsedTimes.IsValidIndex(Index) ? Context.LastUsedTimes[Index] : -UE_BIG_NUMBER;
			if (!IsInRange(Rule, Context.Distance, Context.SignedYaw))
			{
				Choice.Reason += FString::Printf(TEXT(" | %s out_of_range(%.0f-%.0fcm %.0f-%.0fdeg)"), *Rule.Name.ToString(), Rule.MinDistance, Rule.MaxDistance, Rule.MinAngle, Rule.MaxAngle);
				continue;
			}
			if (!IsReady(Rule, LastUsed, Context.Now))
			{
				Choice.Reason += FString::Printf(TEXT(" | %s cooldown(%.2fs left)"), *Rule.Name.ToString(), Rule.Cooldown - (Context.Now - LastUsed));
				continue;
			}
			const float Weight = FMath::Max(Rule.Weight * Rule.TargetTagMultiplier, 0.f);
			if (Weight <= 0.f)
			{
				Choice.Reason += FString::Printf(TEXT(" | %s zero_weight"), *Rule.Name.ToString());
				continue;
			}
			Candidates.Add(Index);
			Weights.Add(Weight);
			Total += Weight;
			Choice.Reason += FString::Printf(TEXT(" | %s candidate(weight=%.2f)"), *Rule.Name.ToString(), Weight);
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

	bool HasEligiblePattern(TConstArrayView<FBFBossPatternRule> Rules, const FBFBossPatternContext& Context)
	{
		for (int32 Index = 0; Index < Rules.Num(); ++Index)
		{
			const FBFBossPatternRule& Rule = Rules[Index];
			const double LastUsed = Context.LastUsedTimes.IsValidIndex(Index) ? Context.LastUsedTimes[Index] : -UE_BIG_NUMBER;
			if (IsInRange(Rule, Context.Distance, Context.SignedYaw) && IsReady(Rule, LastUsed, Context.Now) && Rule.Weight * Rule.TargetTagMultiplier > 0.f)
			{
				return true;
			}
		}
		return false;
	}
}
