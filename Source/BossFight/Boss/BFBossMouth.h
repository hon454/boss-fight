#pragma once

#include "CoreMinimal.h"
#include "BFBossMouth.generated.h"

class USkeletalMeshComponent;

// The bones that give a boss's mouth its direction. The upper jaw runs from UpperJawBone to the mean of UpperTipBones. The
// lower jaw is LowerJawBone, a child of the upper one, that lies along the upper jaw when it sits as in the reference pose.
// The mouth points along a line inside the gape, Lean of the way from the upper jaw to the lower one (user, 2026-12-17: first the
// middle, then the lower jaw's line on the target).
USTRUCT(BlueprintType)
struct BOSSFIGHT_API FBFBossMouth
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mouth")
	FName UpperJawBone;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mouth")
	TArray<FName> UpperTipBones;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mouth")
	FName LowerJawBone;

	// 0 points along the upper jaw, 0.5 along the middle of the gape, 1 along the lower jaw.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mouth", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Lean = 0.5f;

	bool IsSet() const { return !UpperJawBone.IsNone() && !LowerJawBone.IsNone() && UpperTipBones.Num() > 0; }
};

namespace BFBossMouthRules
{
	// Unit direction Lean of the way from the upper jaw to the lower jaw, which is the upper jaw turned by JawOpening. A closed
	// mouth (identity) points along the upper jaw.
	BOSSFIGHT_API FVector GapDirection(const FVector& UpperDirection, const FQuat& JawOpening, float Lean = 0.5f);
}

namespace BFBossMouth
{
	// World directions of the line Lean picks inside the gape and of the upper jaw on the mesh's current pose. False when a bone is missing.
	BOSSFIGHT_API bool Directions(const USkeletalMeshComponent& Mesh, const FBFBossMouth& Mouth, FVector& OutGap, FVector& OutUpper);
	// The same with the lower jaw held at OpeningInUpper, its turn from the reference pose in the upper jaw bone's space, instead
	// of where the pose has it.
	BOSSFIGHT_API bool DirectionsAtOpening(const USkeletalMeshComponent& Mesh, const FBFBossMouth& Mouth, const FQuat& OpeningInUpper, FVector& OutGap,
		FVector& OutUpper);
}
