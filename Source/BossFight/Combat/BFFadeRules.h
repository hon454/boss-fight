#pragma once

#include "CoreMinimal.h"

// A value on its way from one to another in a given time.
struct FBFFade
{
	float From = 0.f;
	float To = 0.f;
	float Elapsed = 0.f;
};

namespace BFFadeRules
{
	// Seconds is the length of the whole way, however far it is. At 0 or below the value is there at once.
	BOSSFIGHT_API float Evaluate(const FBFFade& Fade, float Seconds);
	BOSSFIGHT_API bool IsDone(const FBFFade& Fade, float Seconds);
	// Starts from where the fade is now. A fade that already goes to the value goes on.
	BOSSFIGHT_API FBFFade Redirect(const FBFFade& Fade, float To, float Seconds);
}
