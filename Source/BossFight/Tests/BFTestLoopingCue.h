#pragma once

#if WITH_EDITOR

#include "AbilitySystem/BFGameplayCueNotify_Looping.h"
#include "FXSystemComponent.h"
#include "BFTestLoopingCue.generated.h"

// A particle component that only remembers how it was told to end and which numbers it got. The tests draw nothing, so Niagara gives them none.
// It is active for as long as the test says: a flame whose cue is off lives on until its last particle is gone.
UCLASS(NotBlueprintable)
class UBFTestFXComponent : public UFXSystemComponent
{
	GENERATED_BODY()

public:
	virtual void Deactivate() override { bEnded = true; }
	virtual void DeactivateImmediate() override { bEndedAtOnce = true; }
	void SetBurning(bool bBurning) { SetActiveFlag(bBurning); }

	virtual void SetFloatParameter(FName ParameterName, float Param) override { Floats.Add(ParameterName, Param); }

	bool bEnded = false;
	bool bEndedAtOnce = false;
	TMap<FName, float> Floats;
};

UCLASS(NotBlueprintable)
class ABFTestLoopingCue : public ABFGameplayCueNotify_Looping
{
	GENERATED_BODY()

public:
	void Begin(AActor& Target, const FGameplayCueParameters& Parameters = FGameplayCueParameters()) { WhileActive_Implementation(&Target, Parameters); }
	void End(AActor& Target) { OnRemove_Implementation(&Target, FGameplayCueParameters()); }
	TArray<TObjectPtr<UFXSystemComponent>>& GetParticles() { return LoopingSpawnResults.FxSystemComponents; }
};

#endif
