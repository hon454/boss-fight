#pragma once

#include "CoreMinimal.h"

struct FBFTuningEntry;

// What the panel says about a value beyond what the code of its class says: its Korean name, its group, and when a change takes
// effect. A value that is not here still shows up, under its own name.
namespace BFTuningNames
{
	BOSSFIGHTTUNING_API void Describe(const UObject& Object, FBFTuningEntry& Entry);

	// Empty when the glossary has no Korean name.
	BOSSFIGHTTUNING_API FString FindEnumName(FName QualifiedName);
	BOSSFIGHTTUNING_API FString GetAttackName(const FString& AssetName);

	// The id of the dial that follows the attack chosen at the bottom of the panel.
	extern BOSSFIGHTTUNING_API const TCHAR* const ChosenAttackPlayRate;
	BOSSFIGHTTUNING_API TArray<FString> GetFirstPins(TConstArrayView<FBFTuningEntry> Entries);
	// The asset's name and the property of every dial with a Korean name.
	BOSSFIGHTTUNING_API TArray<TPair<FString, FString>> GetDials();
}
