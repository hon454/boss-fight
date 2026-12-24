#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

class FAutomationTestBase;
class UWorld;

namespace BFTestArenaBoundary
{
	// The boundary of the running Arena map: one, with the arena's settings, with whole rings that hold the player and the dragon.
	void CheckMap(FAutomationTestBase& Test, UWorld& World);
}

#endif
