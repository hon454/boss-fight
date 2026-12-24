#pragma once

#if WITH_EDITOR

#include "Character/BFTrainingDummy.h"
#include "BFTestGuardedDummy.generated.h"

// Keeps whether each blow may be guarded from any side. It never guards.
UCLASS(NotBlueprintable)
class ABFTestGuardedDummy : public ABFTrainingDummy
{
	GENERATED_BODY()

public:
	virtual bool IsGuardingAgainst(const AActor* Attacker, bool bFromAnySide) const override
	{
		GuardedFromAnySide.Add(bFromAnySide);
		return false;
	}

	mutable TArray<bool> GuardedFromAnySide;
};

#endif
