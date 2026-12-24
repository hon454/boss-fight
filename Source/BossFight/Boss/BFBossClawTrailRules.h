#pragma once

#include "Boss/BFBossClawTrailSettings.h"
#include "Combat/BFBoneSweepShape.h"

// How the claws of one paw moved from one pose to the next.
struct FBFBossClawTrailStep
{
	// Montage positions.
	float From = 0.f;
	float To = 0.f;
	// The boss's own time it took.
	double Seconds = 0.0;
	// Of the slowest claw, in cm/s.
	double Speed = 0.0;
};

// What a pose does to the trail of one paw.
enum class EBFBossClawTrailChange : uint8
{
	None,
	Begin,
	Add,
	// The newest edge follows the claws.
	MoveLast,
	End
};

// One end of a trail sheet: from the side of the first claw to past the claw's tip.
struct FBFBossClawTrailEdge
{
	FVector Start = FVector::ZeroVector;
	FVector End = FVector::ZeroVector;
};

namespace BFBossClawTrailRules
{
	// The paw that a hit window with these shapes strikes with, or INDEX_NONE when it strikes with something else.
	BOSSFIGHT_API int32 FindPaw(TConstArrayView<FBFBossClawPaw> Paws, TConstArrayView<FBFBoneSweepShape> Shapes);

	// The last seconds of the step that the trail may draw: those in the hit window and up to LeadSeconds before it. Unset when the claws
	// are slower than MinSpeed or the step ends outside.
	BOSSFIGHT_API TOptional<double> FindDrawnSeconds(const FBFBossClawTrailStep& Step, const FFloatInterval& HitWindow, float LeadSeconds, float MinSpeed);

	// The speed of the slowest claw, in cm/s.
	BOSSFIGHT_API double SlowestSpeed(TConstArrayView<FVector> From, TConstArrayView<FVector> To, double Seconds);

	// bDrawn: FindDrawnSeconds allows the step. Hit stop shakes the mesh in real time while the boss's time hardly moves, so the speed of the
	// claws means nothing in it: the trail neither begins nor ends, and its newest edge follows the claws.
	BOSSFIGHT_API EBFBossClawTrailChange ChooseChange(bool bRecording, bool bDrawn, bool bHitStop);

	// The edges of the trail sheets with the claws' tips where they are, as the settings' ClawSheetWidth and SheetMargin say: always one for
	// each claw. Tips are in order across the paw.
	BOSSFIGHT_API TArray<FBFBossClawTrailEdge> MakeEdges(TConstArrayView<FVector> Tips, float ClawSheetWidth, float SheetMargin);
}
