#pragma once

#include "CoreMinimal.h"

struct FBFBossDive;

// How far forward the clip itself takes the root from now to the end of each part of the way.
struct FBFBossDiveTravel
{
	float Glide = 0.f;
	float Impact = 0.f;
	float Stop = 0.f;
};

// Where the root is at the end of each part of the way, at the height it has now.
struct FBFBossDivePath
{
	FVector Glide = FVector::ZeroVector;
	FVector Impact = FVector::ZeroVector;
	FVector Stop = FVector::ZeroVector;
};

namespace BFBossDiveRules
{
	// Room tells how far the root may go from a place in a direction. The slide after the impact is never longer than the clip's.
	BOSSFIGHT_API FBFBossDivePath PlanPath(const FBFBossDive& Dive, const FBFBossDiveTravel& Travel, const FVector& Root, const FVector& Facing, const FVector& Target,
		TFunctionRef<float(const FVector& Start, const FVector& Direction)> Room);
}
