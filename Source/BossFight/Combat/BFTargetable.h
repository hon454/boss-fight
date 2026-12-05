#pragma once

#include "UObject/Interface.h"
#include "BFTargetable.generated.h"

USTRUCT(BlueprintType)
struct FBFLockOnPoint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lock-On")
	FName SocketName;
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
};
