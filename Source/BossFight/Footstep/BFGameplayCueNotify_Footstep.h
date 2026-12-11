#pragma once

#include "GameplayCueNotify_Static.h"
#include "BFGameplayCueNotify_Footstep.generated.h"

class UBFFootstepComponent;
class UBFFootstepSettings;
struct FBFFootstepDust;

UCLASS(Abstract)
class BOSSFIGHT_API UBFGameplayCueNotify_Footstep : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

public:
	virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Footstep")
	TObjectPtr<const UBFFootstepSettings> Settings;

private:
	void PlaySound(AActor& Target, UBFFootstepComponent& Footstep, int32 CellIndex, int32 ArmorCellIndex, const FVector& Location) const;
	void WriteDust(const AActor& Target, const FBFFootstepDust& Dust, const FVector& Location, const FVector& Normal, int32 StrengthValue) const;
};
