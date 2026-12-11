#pragma once

#include "Components/ActorComponent.h"
#include "Footstep/BFFootstepTypes.h"
#include "GameplayTagContainer.h"
#include "BFFootstepComponent.generated.h"

class UBFFootstepSettings;

UCLASS(ClassGroup = (BossFight), meta = (BlueprintSpawnableComponent))
class BOSSFIGHT_API UBFFootstepComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBFFootstepComponent();

	// Keeps the per-foot minimum interval. Returns false, and logs it, for a step that comes too soon after the last one of that foot.
	bool TryAcceptStep(EBFFoot Foot);

	int32 ConsumeFootVariant(int32 CellIndex, int32 Count, float Random01);
	int32 ConsumeArmorVariant(int32 CellIndex, int32 Count, float Random01);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Footstep")
	TObjectPtr<const UBFFootstepSettings> Settings;

private:
	static int32 ConsumeVariant(TMap<int32, int32>& LastVariants, int32 CellIndex, int32 Count, float Random01);

	double LastStepSeconds[2] = { -1.0, -1.0 };
	TMap<int32, int32> LastFootVariants;
	TMap<int32, int32> LastArmorVariants;
};
