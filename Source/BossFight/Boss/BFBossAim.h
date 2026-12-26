#pragma once

#include "CoreMinimal.h"
#include "BFBossAim.generated.h"

// How one strike of an attack is aimed at the target's place. The montage has a motion warping window for WarpTarget between the strike before
// and this one. In that window the clip's own way turns about Pivot and slides along the line from Pivot to Reach, so that Reach comes to the
// target. The places are in the space of the root at the end of that window as the clip alone would leave it: X ahead, Y to the right.
USTRUCT(BlueprintType)
struct FBFBossAim
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Aim")
	FName WarpTarget;

	// When the aim stops following the target, in montage seconds.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Aim", meta = (ClampMin = 0.0, Units = "s"))
	float LockPosition = 0.f;

	// Where the strike hits.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Aim", meta = (Units = "cm"))
	FVector Reach = FVector::ZeroVector;

	// Where the paw stands that must not slide while the body turns.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Aim", meta = (Units = "cm"))
	FVector Pivot = FVector::ZeroVector;

	// The farthest place that the clip still takes the root to.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Aim", meta = (Units = "cm"))
	FVector Farthest = FVector::ZeroVector;

	// How much shorter the way may become. More than the clip's own way in the window takes the boss back for that long.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Aim", meta = (ClampMin = 0.0, Units = "cm"))
	float MaxShorter = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Aim", meta = (ClampMin = 0.0, Units = "cm"))
	float MaxLonger = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Aim", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float MaxTurn = 0.f;

	// How far inside the ring that stops the boss a longer way must end. Wider than the radius of its capsule.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Aim", meta = (ClampMin = 0.0, Units = "cm"))
	float ArenaMargin = 0.f;
};
