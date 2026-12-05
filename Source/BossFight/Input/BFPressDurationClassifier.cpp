#include "Input/BFPressDurationClassifier.h"

void FBFPressDurationClassifier::Press(double Now)
{
	PressTime = Now;
	bPressed = true;
	bLongHolding = false;
}

void FBFPressDurationClassifier::Update(double Now, double LongPressSeconds)
{
	if (bPressed && !bLongHolding && Now - PressTime >= LongPressSeconds)
	{
		bLongHolding = true;
	}
}

bool FBFPressDurationClassifier::Release(double Now, double LongPressSeconds)
{
	if (!bPressed)
	{
		return false;
	}

	Update(Now, LongPressSeconds);
	const bool bShortRelease = !bLongHolding;
	bPressed = false;
	bLongHolding = false;
	return bShortRelease;
}
