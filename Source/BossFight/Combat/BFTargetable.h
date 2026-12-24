#pragma once

#include "UObject/Interface.h"
#include "BFTargetable.generated.h"

USTRUCT(BlueprintType)
struct FBFLockOnPoint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lock-On")
	FName BoneName;
};

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UBFTargetable : public UInterface
{
	GENERATED_BODY()
};

class BOSSFIGHT_API IBFTargetable
{
	GENERATED_BODY()

public:
	virtual TConstArrayView<FBFLockOnPoint> GetLockOnPoints() const = 0;

	// Where a lock-on to the bone looks, given where the bone is. A target that shakes from hits can keep the camera out of it.
	virtual FVector SteadyLockOnPoint(FName BoneName, const FVector& Location) const { return Location; }
};
