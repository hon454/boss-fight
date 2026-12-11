#pragma once

#include "Combat/BFTargetable.h"
#include "Engine/DataAsset.h"
#include "BFLockOnPointSet.generated.h"

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFLockOnPointSet : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On")
	TArray<FBFLockOnPoint> Points;
};
