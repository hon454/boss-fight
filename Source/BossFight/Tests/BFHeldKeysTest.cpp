#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "EnhancedActionKeyMapping.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Input/BFHeldKeyRules.h"
#include "Input/BFHeldKeys.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHeldKeysTest, "BossFight.Input.HeldKeys",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHeldKeyRulesTest, "BossFight.Input.HeldKeyRules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

// Q-007 review: the pause menu's restart keeps the held buttons inert until they are pressed again, as the retry after a death does.
bool FBFHeldKeysTest::RunTest(const FString& Parameters)
{
	const FKey Guard = EKeys::Gamepad_LeftShoulder;
	const FKey Dodge = EKeys::Gamepad_FaceButton_Right;
	const FKey Flask = EKeys::Gamepad_FaceButton_Left;
	const FKey Move = EKeys::W;

	FBFHeldKeys Keys;
	TestFalse(TEXT("A first press goes through"), Keys.KeyDown(Guard, false));
	TestFalse(TEXT("A repeat of a live key goes through"), Keys.KeyDown(Guard, true));
	TestFalse(TEXT("A first press of another key goes through"), Keys.KeyDown(Dodge, false));
	Keys.KeyUp(Dodge);
	TestFalse(TEXT("A key let go is no longer held"), Keys.IsHeld(Dodge));
	TestFalse(TEXT("Another key held"), Keys.KeyDown(Move, false));

	Keys.KeepHeldInert({ Guard, Dodge, Flask });
	TestTrue(TEXT("The held guard key is kept inert"), Keys.IsInert(Guard));
	TestFalse(TEXT("A key let go before is not kept inert"), Keys.IsInert(Dodge));
	TestFalse(TEXT("A key never pressed is not kept inert"), Keys.IsInert(Flask));
	TestFalse(TEXT("A held key left out of the list is not kept inert"), Keys.IsInert(Move));
	TestTrue(TEXT("The kept key's repeats are dropped"), Keys.KeyDown(Guard, true));
	TestTrue(TEXT("The kept key's repeats stay dropped"), Keys.KeyDown(Guard, true));
	TestFalse(TEXT("The repeats of a key left out go through"), Keys.KeyDown(Move, true));
	TestFalse(TEXT("The first press of the key let go before goes through"), Keys.KeyDown(Dodge, false));

	Keys.KeyUp(Guard);
	TestFalse(TEXT("Letting go of the kept key ends it"), Keys.IsInert(Guard));
	TestFalse(TEXT("The kept key pressed again goes through"), Keys.KeyDown(Guard, false));
	TestFalse(TEXT("Its repeats go through"), Keys.KeyDown(Guard, true));

	Keys.KeepHeldInert({ Guard });
	TestTrue(TEXT("Kept inert again"), Keys.IsInert(Guard));
	TestFalse(TEXT("A new press without a release first goes through"), Keys.KeyDown(Guard, false));
	TestFalse(TEXT("A new press ends it"), Keys.IsInert(Guard));

	// Q-025 review: the application lost the focus, and a key can have come up unseen.
	FBFHeldKeys Away;
	Away.KeyDown(Guard, false);
	Away.KeepHeldInert({ Guard });
	Away.KeyDown(Move, false);
	Away.ForgetHeld();
	TestFalse(TEXT("After the focus is lost no key counts as held"), Away.IsHeld(Move) || Away.IsHeld(Guard));
	TestTrue(TEXT("The kept key's repeats are still dropped after the focus is lost"), Away.KeyDown(Guard, true));
	TestTrue(TEXT("A repeat after the focus is lost counts as held again"), Away.IsHeld(Guard));
	TestFalse(TEXT("A new press of the kept key goes through after the focus is lost"), Away.KeyDown(Guard, false));
	TestFalse(TEXT("The new press ends it"), Away.IsInert(Guard));

	FBFHeldKeys Late;
	TestFalse(TEXT("A repeat of a key held from before the tracking goes through"), Late.KeyDown(Guard, true));
	TestTrue(TEXT("It counts as held"), Late.IsHeld(Guard));
	Late.KeepHeldInert({ Guard });
	TestTrue(TEXT("It can be kept inert"), Late.KeyDown(Guard, true));
	return true;
}

namespace BFHeldKeyRulesTest
{
	UInputAction* MakeAction(const TCHAR* Name, EInputActionValueType ValueType)
	{
		UInputAction* Action = NewObject<UInputAction>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UInputAction::StaticClass(), Name));
		Action->ValueType = ValueType;
		return Action;
	}
}

// Which held keys the restart keeps inert, read from a mapping context made for the test.
bool FBFHeldKeyRulesTest::RunTest(const FString& Parameters)
{
	using BFHeldKeyRulesTest::MakeAction;
	UInputAction* Guard = MakeAction(TEXT("IA_Test_Guard"), EInputActionValueType::Boolean);
	UInputAction* Dodge = MakeAction(TEXT("IA_Test_Dodge"), EInputActionValueType::Boolean);
	UInputAction* Move = MakeAction(TEXT("IA_Test_Move"), EInputActionValueType::Axis2D);
	UInputAction* Zoom = MakeAction(TEXT("IA_Test_Zoom"), EInputActionValueType::Axis1D);
	UInputMappingContext* Context = NewObject<UInputMappingContext>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UInputMappingContext::StaticClass(), TEXT("IMC_Test_HeldKeys")));
	Context->MapKey(Guard, EKeys::RightMouseButton);
	Context->MapKey(Guard, EKeys::Gamepad_LeftShoulder);
	Context->MapKey(Dodge, EKeys::SpaceBar);
	Context->MapKey(Dodge, EKeys::Gamepad_FaceButton_Right);
	Context->MapKey(Dodge, EKeys::SpaceBar);
	Context->MapKey(Guard, EKeys::Gamepad_LeftTriggerAxis);
	for (const FKey& Key : { EKeys::W, EKeys::A, EKeys::S, EKeys::D, EKeys::Gamepad_Left2D })
	{
		Context->MapKey(Move, Key);
	}
	Context->MapKey(Zoom, EKeys::MouseWheelAxis);
	Context->MapKey(Zoom, EKeys::Gamepad_DPad_Up);

	const TArray<FKey> Keys = BFHeldKeyRules::FindButtonKeys(Context->GetMappings());
	UE_LOG(LogTemp, Log, TEXT("BFHeldKeyRules test keys=[%s]"), *FString::JoinBy(Keys, TEXT(", "), [](const FKey& Key) { return Key.ToString(); }));
	TestEqual(TEXT("The button keys of the Boolean actions, each once"), Keys,
		TArray<FKey>({ EKeys::RightMouseButton, EKeys::Gamepad_LeftShoulder, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Right }));
	for (const FKey& Key : { EKeys::W, EKeys::A, EKeys::S, EKeys::D, EKeys::Gamepad_Left2D })
	{
		TestFalse(FString::Printf(TEXT("The movement key %s is left out"), *Key.ToString()), Keys.Contains(Key));
	}
	TestEqual(TEXT("The keys of the action that stays live are left out"), BFHeldKeyRules::FindButtonKeys(Context->GetMappings(), Dodge),
		TArray<FKey>({ EKeys::RightMouseButton, EKeys::Gamepad_LeftShoulder }));
	TestEqual(TEXT("The digital keys of one action, each once"), BFHeldKeyRules::FindActionKeys(Context->GetMappings(), *Dodge),
		TArray<FKey>({ EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Right }));
	TestEqual(TEXT("An analog key is not among an action's digital keys"), BFHeldKeyRules::FindActionKeys(Context->GetMappings(), *Guard),
		TArray<FKey>({ EKeys::RightMouseButton, EKeys::Gamepad_LeftShoulder }));
	TestFalse(TEXT("An analog key of a Boolean action is left out"), Keys.Contains(EKeys::Gamepad_LeftTriggerAxis));
	TestFalse(TEXT("A digital key of an Axis1D action is left out"), Keys.Contains(EKeys::Gamepad_DPad_Up));
	TestEqual(TEXT("The pressed move keys move the pawn"),
		BFHeldKeyRules::FindMoveSources(Context->GetMappings(), *Move, [](const FKey& Key) { return Key == EKeys::W || Key == EKeys::D || Key == EKeys::SpaceBar; }),
		TArray<FKey>({ EKeys::W, EKeys::D }));
	TestEqual(TEXT("With no move key pressed the stick does"), BFHeldKeyRules::FindMoveSources(Context->GetMappings(), *Move, [](const FKey&) { return false; }),
		TArray<FKey>({ EKeys::Gamepad_Left2D }));
	return true;
}

#endif
