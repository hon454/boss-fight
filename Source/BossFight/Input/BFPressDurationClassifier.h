#pragma once

#include "CoreMinimal.h"

class BOSSFIGHT_API FBFPressDurationClassifier
{
public:
	void Press(double Now);
	void Update(double Now, double LongPressSeconds);
	bool Release(double Now, double LongPressSeconds);

	bool IsPressed() const { return bPressed; }
	bool IsLongHolding() const { return bLongHolding; }

private:
	double PressTime = 0.0;
	bool bPressed = false;
	bool bLongHolding = false;
};
