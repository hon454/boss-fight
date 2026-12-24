#pragma once

#include "CoreMinimal.h"

namespace BFBossHitReactionRules
{
	struct FBFFlinchSpring
	{
		FVector Position = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
	};

	// The speed that takes a resting spring to Distance at its first peak.
	BOSSFIGHT_API double KickSpeed(double Distance, double FrequencyHz, double DampingRatio);

	// The exact solution of an underdamped spring that pulls back to zero, so the result does not depend on the frame rate.
	BOSSFIGHT_API void StepSpring(FBFFlinchSpring& Spring, double DeltaSeconds, double FrequencyHz, double DampingRatio);

	// Level, from the attacker to the impact, tilted up by UpwardBias. Right above the attacker the impact normal decides.
	BOSSFIGHT_API FVector PushDirection(const FVector& AttackerLocation, const FVector& ImpactPoint, const FVector& ImpactNormal, double UpwardBias);

	// The rotation about Pivot that moves End by Push, as far as a rotation can. When a push of FullDistance would turn it past
	// MaxAngleRadians, every push turns it less in proportion. Stopping at the limit instead would take a small push there in one frame.
	BOSSFIGHT_API FQuat PushRotation(const FVector& Pivot, const FVector& End, const FVector& Push, double FullDistance, double MaxAngleRadians);

	// The factor that keeps the summed pushes of one part within MaxDistance.
	BOSSFIGHT_API double StackScale(double SummedDistance, double MaxDistance);

	struct FBFLegReach
	{
		// Where the flinch puts it.
		FVector Hip = FVector::ZeroVector;
		FVector Foot = FVector::ZeroVector;
		double Upper = 0.0;
		double Lower = 0.0;
		// From the hip to the foot before the flinch.
		double ClipDistance = 0.0;
	};

	// The shift of the body, no longer than MaxDistance, that keeps a flinch from bending the legs far while their feet stay. The
	// straighter a leg is, the more its joint turns for the same move of the hip, so the limits are angles of the joint: a leg alone
	// folds by 0.21 radians at most and opens by 0.30 of the bend it has in the clip. A leg that is straight in the clip never has to
	// reach past its length. The limits set in smoothly, so the shift does not jump while the clip straightens a leg.
	BOSSFIGHT_API FVector ReachCorrection(TConstArrayView<FBFLegReach> Legs, double MaxDistance);

	struct FBFLegPose
	{
		FVector Hip = FVector::ZeroVector;
		FVector Knee = FVector::ZeroVector;
		FVector Foot = FVector::ZeroVector;
	};

	// The point that the knee of a flinching leg aims at once the foot is back in place. Clip is the leg before the flinch, and
	// Flinched has the foot that is held. ClipSide is the way the joint bends in the clip. The knee goes sideways as far as the
	// flinch pushes it, but half of the bend that the flinch adds goes to that side. A leg that is almost straight would otherwise
	// snap over when the push takes the knee past the line from the hip to the foot.
	BOSSFIGHT_API FVector KneeAim(const FBFLegPose& Clip, const FBFLegPose& Flinched, const FVector& ClipSide);

	// Where the stretch began that the montage just played up to Position. The last frame ended at PreviousPosition, and the montage
	// moved by Moved since. When these do not add up, the montage jumped and did not play what lies in between.
	BOSSFIGHT_API double StretchStart(double PreviousPosition, double Moved, double Position, double SectionStart);

	// When the montage jumped: what it still played up to PreviousSectionEnd, the end of the section it left.
	BOSSFIGHT_API TOptional<FFloatInterval> StretchBeforeJump(double PreviousPosition, double Moved, double Position, double PreviousSectionEnd);

	// How much of the flinch may show at a moment of the montage: 1 far from the window, falling to 0 over FadeLength. It is 0 from
	// the last frame before the window opens, because the first sweep starts from the pose of that frame. A window in the stretch
	// from StretchStart to Position still counts. NextMove is how far the next frame can go. All are montage seconds.
	BOSSFIGHT_API double WindowWeight(double StretchStart, double Position, double NextMove, const FFloatInterval& Window, double FadeLength);

	// Follows a falling target at once and a rising one over FadeSeconds, so the flinch never comes back in one frame.
	BOSSFIGHT_API double StepWeight(double Current, double Target, double DeltaSeconds, double FadeSeconds);
}
