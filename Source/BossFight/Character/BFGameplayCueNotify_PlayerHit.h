#pragma once

#include "GameplayCueNotify_Burst.h"
#include "BFGameplayCueNotify_PlayerHit.generated.h"

// An attack that cuts carries its own sound (GameplayCue.Hit.Slash), so the player answers it with other effects than a strike.
UCLASS(Abstract)
class BOSSFIGHT_API UBFGameplayCueNotify_PlayerHit : public UGameplayCueNotify_Burst
{
	GENERATED_BODY()

public:
	const FGameplayCueNotify_BurstEffects& SelectBurstEffects(const FGameplayCueParameters& Parameters) const;

protected:
	virtual bool OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) const override;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GCN Effects")
	FGameplayCueNotify_BurstEffects SlashBurstEffects;
};
