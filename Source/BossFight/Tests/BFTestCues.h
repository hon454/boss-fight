#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"

namespace BFTestCues
{
	// Loads every cue class of the cue manager's runtime set. The manager loads them in the background from the start of the editor and
	// holds a cue back until its class is in. A test ticks its world inside one engine frame, so a cue held back never comes on in it.
	// An error in the log fails the test.
	BOSSFIGHT_API void FinishLoading();
}

#endif
