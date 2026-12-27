#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Character/BFPlayerMovementSettings.h"
#include "Misc/AutomationTest.h"

// The settings the player's character uses. Null, with an error in Test, if they do not load or have no speed or acceleration.
inline const UBFPlayerMovementSettings* BFLoadPlayerMovement(FAutomationTestBase& Test)
{
	const UBFPlayerMovementSettings* Movement = LoadObject<UBFPlayerMovementSettings>(nullptr, TEXT("/Game/_BossFight/Player/Data/DA_PlayerMovement.DA_PlayerMovement"));
	return Test.TestTrue(TEXT("The player's movement settings load, with speeds and an acceleration"), Movement && Movement->WalkSpeed > 0.f && Movement->RunSpeed > 0.f && Movement->MaxAcceleration > 0.f) ? Movement : nullptr;
}

#endif
