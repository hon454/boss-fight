#pragma once

#include "CoreMinimal.h"

enum class ECommonInputType : uint8;

namespace BFMenuSelectionRules
{
	// Whether a cursor event is the player's mouse moving, so the button under it takes the selection. Slate also sends events for a cursor
	// that rests, and CommonUI puts the cursor on the focused button while the pad is the input. PreviousPosition is unset when the engine may
	// have moved the cursor since the last event, and that event only says where the cursor is now.
	BOSSFIGHT_API bool IsMouseMove(const TOptional<FVector2D>& PreviousPosition, const FVector2D& Position, ECommonInputType InputType);

	// Whether the selection moves from one button to another, which the move sound marks. Previous is null for the first selection of an
	// opened menu, and a focus that comes back finds the button it left.
	BOSSFIGHT_API bool IsSelectionMove(const UObject* Previous, const UObject* Selected);
}
