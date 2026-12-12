#pragma once

#include "Engine/DataAsset.h"
#include "BFShieldDefinition.generated.h"

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFShieldDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guard", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float GuardedDamageNegationPhysical = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guard", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float GuardedDamageNegationFire = 0.f;
};
