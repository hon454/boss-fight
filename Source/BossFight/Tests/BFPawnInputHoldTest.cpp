#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Character/BFPlayerCharacter.h"
#include "Player/BFPlayerController.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPawnInputHoldTest, "BossFight.Input.PawnInputHold",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

// The intro and the tuning panel hold the pawn's input at the same time, and either can let go first.
bool FBFPawnInputHoldTest::RunTest(const FString& Parameters)
{
	// Without a local player the controller has no held keys to look at, and says so.
	AddExpectedMessagePlain(TEXT("cannot keep the held buttons inert"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, -1);
	FBFTestWorld World;
	UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, BFTestWorldData::PlayerBlueprintClassPath);
	ABFPlayerCharacter* Player = PlayerClass ? World.Get()->SpawnActor<ABFPlayerCharacter>(PlayerClass) : nullptr;
	ABFPlayerController* Controller = World.Spawn<ABFPlayerController>();
	if (!TestTrue(TEXT("The player and its controller spawn"), Player && Controller))
	{
		return false;
	}
	Controller->SetAsLocalPlayerController();
	Controller->Possess(Player);
	const auto Step = [&](const TCHAR* What, EBFInputHoldReason Reason, bool bHold, bool bHears)
	{
		Controller->SetPawnInputHeld(Reason, bHold);
		TestEqual(What, Player->InputEnabled(), bHears);
	};
	using enum EBFInputHoldReason;
	TestTrue(TEXT("The pawn hears its input at first"), Player->InputEnabled());
	Step(TEXT("A release without a hold changes nothing"), Tuning, false, true);

	Step(TEXT("The intro holds the input"), Intro, true, false);
	Step(TEXT("A release for another reason does not give it back"), Tuning, false, false);
	Step(TEXT("The panel holds it too"), Tuning, true, false);
	Step(TEXT("The end of the intro leaves the panel's hold"), Intro, false, false);
	Step(TEXT("The end of the panel gives it back"), Tuning, false, true);

	Step(TEXT("The panel holds the input first"), Tuning, true, false);
	Step(TEXT("The intro holds it too"), Intro, true, false);
	Step(TEXT("The end of the panel leaves the intro's hold"), Tuning, false, false);
	Step(TEXT("The end of the intro gives it back"), Intro, false, true);

	Step(TEXT("A hold taken twice"), Tuning, true, false);
	Step(TEXT("for one reason"), Tuning, true, false);
	Step(TEXT("ends with one release"), Tuning, false, true);
	return true;
}

#endif
