#include "Footstep/BFFootstepComponent.h"

#include "BossFight.h"
#include "Engine/World.h"
#include "Footstep/BFFootstepRules.h"
#include "Footstep/BFFootstepSettings.h"

UBFFootstepComponent::UBFFootstepComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UBFFootstepComponent::TryAcceptStep(EBFFoot Foot)
{
	const UWorld* World = GetWorld();
	if (!World || !Settings)
	{
		return false;
	}

	const double Now = World->GetTimeSeconds();
	double& LastStep = LastStepSeconds[Foot == EBFFoot::Left ? 0 : 1];
	if (!BFFootstepRules::ShouldAcceptStep(LastStep, Now, Settings->MinFootIntervalSeconds))
	{
		UE_LOG(LogBossFight, Log, TEXT("BFFootstep rejected time=%.4f foot=%s since_last=%.4f min=%.3f"), Now, *UEnum::GetValueAsString(Foot), Now - LastStep,
			Settings->MinFootIntervalSeconds);
		return false;
	}
	LastStep = Now;
	return true;
}

int32 UBFFootstepComponent::ConsumeFootVariant(int32 CellIndex, int32 Count, float Random01)
{
	return ConsumeVariant(LastFootVariants, CellIndex, Count, Random01);
}

int32 UBFFootstepComponent::ConsumeArmorVariant(int32 CellIndex, int32 Count, float Random01)
{
	return ConsumeVariant(LastArmorVariants, CellIndex, Count, Random01);
}

int32 UBFFootstepComponent::ConsumeVariant(TMap<int32, int32>& LastVariants, int32 CellIndex, int32 Count, float Random01)
{
	const int32* Previous = LastVariants.Find(CellIndex);
	const int32 Pick = BFFootstepRules::PickVariant(Count, Previous ? *Previous : INDEX_NONE, Random01);
	LastVariants.Add(CellIndex, Pick);
	return Pick;
}
