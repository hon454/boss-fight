#pragma once

#include "CoreMinimal.h"
#include "BFSlashEffectRules.generated.h"

struct FHitResult;

USTRUCT(BlueprintType)
struct FBFSlashPlacement
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Placement", meta = (ClampMin = 0.0, Units = "cm"))
	float TowardAttacker = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Placement", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float TowardBodyCenter = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Placement", meta = (Units = "cm"))
	float Up = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Direction", meta = (ClampMin = 0.0, ClampMax = 1.0, Units = "Multiplier"))
	float VerticalScale = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Direction", meta = (ClampMin = 0.0, Units = "Multiplier"))
	float AttackerLean = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Direction", meta = (ClampMin = 0.0, Units = "Multiplier"))
	float UpLean = 0.f;
};

namespace BFSlashEffectRules
{
	// The way the blade moved in the sweep step that struck. A step without movement, or no hit, gives the fallback.
	BOSSFIGHT_API FVector GetCutDirection(const FHitResult* Hit, const FVector& Fallback);

	// X lies along the cut as the placement bends it, Z is as close to up as X lets it be.
	BOSSFIGHT_API FTransform PlaceEffect(const FVector& HitPoint, const FVector& CutDirection, const FVector& AttackerLocation, const FVector& BodyCenter, const FBFSlashPlacement& Placement);
}
