#pragma once

#include "GameplayCueNotify_Burst.h"
#include "BFGameplayCueNotify_FloorMark.generated.h"

class UBFFloorMarkSettings;

// A burst that also leaves its marks on the floor.
UCLASS(Abstract)
class BOSSFIGHT_API UBFGameplayCueNotify_FloorMark : public UGameplayCueNotify_Burst
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GCN Effects")
	TObjectPtr<const UBFFloorMarkSettings> FloorMarks;

protected:
	virtual bool OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) const override;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
