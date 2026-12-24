#pragma once

#if WITH_EDITOR

#include "AbilitySystem/BFGameplayCueNotify_Looping.h"
#include "FXSystemComponent.h"
#include "BFTestLoopingCue.generated.h"

// A particle component that only remembers whether it was told to end at once and which numbers it got. The tests draw nothing, so Niagara gives them none.
UCLASS(NotBlueprintable)
class UBFTestFXComponent : public UFXSystemComponent
{
	GENERATED_BODY()

public:
	virtual void DeactivateImmediate() override { bEndedAtOnce = true; }

	virtual void SetFloatParameter(FName ParameterName, float Param) override { Floats.Add(ParameterName, Param); }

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
