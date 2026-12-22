#pragma once

#if WITH_EDITOR

#include "AbilitySystem/BFGameplayCueNotify_Looping.h"
#include "FXSystemComponent.h"
#include "BFTestLoopingCue.generated.h"

// A particle component that only remembers whether it was told to end at once. The tests draw nothing, so Niagara gives them none.
UCLASS(NotBlueprintable)
class UBFTestFXComponent : public UFXSystemComponent
{
	GENERATED_BODY()

public:
	virtual void DeactivateImmediate() override { bEndedAtOnce = true; }

	bool bEndedAtOnce = false;
};

UCLASS(NotBlueprintable)
class ABFTestLoopingCue : public ABFGameplayCueNotify_Looping
{
	GENERATED_BODY()

public:
	void Begin(AActor& Target) { WhileActive_Implementation(&Target, FGameplayCueParameters()); }
	void End(AActor& Target) { OnRemove_Implementation(&Target, FGameplayCueParameters()); }
	TArray<TObjectPtr<UFXSystemComponent>>& GetParticles() { return LoopingSpawnResults.FxSystemComponents; }
};

#endif
