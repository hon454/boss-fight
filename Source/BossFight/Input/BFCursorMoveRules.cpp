#include "Input/BFCursorMoveRules.h"

bool BFCursorMoveRules::IsBeyondAnyMouse(const FVector2f& Delta)
{
	return FMath::Abs(Delta.X) > MaxMouseStep || FMath::Abs(Delta.Y) > MaxMouseStep;
}

bool BFCursorMoveRules::ShouldDrop(bool bCursorCaptured, const FVector2f& Delta)
{
	return bCursorCaptured && IsBeyondAnyMouse(Delta);
}
