#pragma once

#include "CoreMinimal.h"

struct FBFTuningEntry;
class UWorld;

// Most of the game reads its settings when it needs them. These functions reach the parts that keep a copy from the start of play.
namespace BFTuningApply
{
	// False when it has to wait: a new weapon shape in the middle of a swing would drop the swing's hits.
	BOSSFIGHTTUNING_API bool Apply(UWorld& World, const FBFTuningEntry& Entry);
	// What overrides the value now, for a note at its line. Empty when nothing does.
	BOSSFIGHTTUNING_API FString FindOverride(const FBFTuningEntry& Entry);
}
