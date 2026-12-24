#include "Boss/BFBossClawTrailRules.h"

int32 BFBossClawTrailRules::FindPaw(TConstArrayView<FBFBossClawPaw> Paws, TConstArrayView<FBFBoneSweepShape> Shapes)
{
	return Paws.IndexOfByPredicate([Shapes](const FBFBossClawPaw& Paw)
	{
		return Shapes.ContainsByPredicate([&Paw](const FBFBoneSweepShape& Shape) { return Shape.Bone == Paw.HitBone; });
	});
}

TOptional<double> BFBossClawTrailRules::FindDrawnSeconds(const FBFBossClawTrailStep& Step, const FFloatInterval& HitWindow, float LeadSeconds, float MinSpeed)
{
	const float Way = Step.To - Step.From;
	if (Way <= 0.f || Step.Seconds <= 0.0 || Step.Speed < MinSpeed)
	{
		return TOptional<double>();
	}
	// The lead is in the boss's seconds, the window is in the montage's.
	const double Rate = Way / Step.Seconds;
	const double Start = FMath::Max<double>(Step.From, HitWindow.Min - LeadSeconds * Rate);
	return Step.To > Start && Step.To <= HitWindow.Max ? (Step.To - Start) / Rate : TOptional<double>();
}

double BFBossClawTrailRules::SlowestSpeed(TConstArrayView<FVector> From, TConstArrayView<FVector> To, double Seconds)
{
	if (From.Num() != To.Num() || From.IsEmpty() || Seconds <= 0.0)
	{
		return 0.0;
	}
	double Shortest = FVector::Dist(From[0], To[0]);
	for (int32 Index = 1; Index < From.Num(); ++Index)
	{
		Shortest = FMath::Min(Shortest, FVector::Dist(From[Index], To[Index]));
	}
	return Shortest / Seconds;
}

EBFBossClawTrailChange BFBossClawTrailRules::ChooseChange(bool bRecording, bool bDrawn, bool bHitStop)
{
	if (bHitStop)
	{
		return bRecording ? EBFBossClawTrailChange::MoveLast : EBFBossClawTrailChange::None;
	}
	if (bRecording)
	{
		return bDrawn ? EBFBossClawTrailChange::Add : EBFBossClawTrailChange::End;
	}
	return bDrawn ? EBFBossClawTrailChange::Begin : EBFBossClawTrailChange::None;
}

TArray<FBFBossClawTrailEdge> BFBossClawTrailRules::MakeEdges(TConstArrayView<FVector> Tips, float ClawSheetWidth, float SheetMargin)
{
	TArray<FBFBossClawTrailEdge> Edges;
	const FVector Across = Tips.IsEmpty() ? FVector::ZeroVector : (Tips.Last() - Tips[0]).GetSafeNormal();
	for (const FVector& Tip : Tips)
	{
		Edges.Add({ Tip - Across * ClawSheetWidth, Tip + Across * SheetMargin });
	}
	return Edges;
}
