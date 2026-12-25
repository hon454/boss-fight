#pragma once

#include "GameplayCueNotify_Burst.h"
#include "BFGameplayCueNotify_Slash.generated.h"

class UBFSlashEffectSettings;

UCLASS(Abstract)
class BOSSFIGHT_API UBFGameplayCueNotify_Slash : public UGameplayCueNotify_Burst
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GCN Effects")
	TObjectPtr<const UBFSlashEffectSettings> Settings;

protected:
	virtual bool OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) const override;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
