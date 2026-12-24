#pragma once

#include "CoreMinimal.h"
#include "BFBossDive.generated.h"

// How an attack moves the boss onto the place where its target stood when the facing locked. The montage has one motion warping window for
// each target; the windows set the times. Without target names the attack keeps the root motion of its clips.
USTRUCT(BlueprintType)
struct FBFBossDive
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dive")
	FName GlideTarget;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dive")
	FName ImpactTarget;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dive")
	FName StopTarget;

	// How far ahead of its root the boss strikes.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dive", meta = (ClampMin = 0.0, Units = "cm"))
	float ImpactReach = 0.f;

	// The part of the change to the clip's own way that the glide takes. The way from the glide's end to the impact takes the rest.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dive", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float GlideShare = 0.8f;

	// A target less far ahead than this is passed over. How far it is to the side stays as it is, so the boss never dives sideways or back.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dive", meta = (ClampMin = 0.0, Units = "cm"))
	float MinDistance = 0.f;

	// The boss falls short of a target farther than this, in any direction.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dive", meta = (ClampMin = 0.0, Units = "cm"))
	float MaxDistance = 0.f;

	// How far inside the ring that stops the boss its root comes to rest. Wider than the radius of its capsule.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dive", meta = (ClampMin = 0.0, Units = "cm"))
	float ArenaMargin = 0.f;

	bool IsSet() const { return !GlideTarget.IsNone() && !ImpactTarget.IsNone() && !StopTarget.IsNone(); }
};
