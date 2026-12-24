#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFGameplayTags.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Input/BFInputConfig.h"
#include "Input/CommonUIInputSettings.h"
#include "UI/BFControlsGuideRules.h"
#include "UI/BFPauseRules.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPauseCanOpenTest, "BossFight.UI.Pause.Rules.CanOpen",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPauseActionKeysTest, "BossFight.UI.Pause.ActionKeys",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFControlsGuideRowsTest, "BossFight.UI.Pause.ControlsGuide.Rows",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFPauseMenuTestData
{
	const TCHAR* MappingContextPath = TEXT("/Game/_BossFight/Input/IMC_Player.IMC_Player");
	const TCHAR* InputConfigPath = TEXT("/Game/_BossFight/Input/DA_InputConfig.DA_InputConfig");

	TArray<FKey> UIActionKeys(const FGameplayTag& Tag)
	{
		TArray<FKey> Keys;
		if (const FUIInputAction* Action = UCommonUIInputSettings::Get().FindAction(FUIActionTag::ConvertChecked(Tag)))
		{
			for (const FUIActionKeyMapping& Mapping : Action->KeyMappings)
			{
				Keys.AddUnique(Mapping.Key);
			}
		}
		return Keys;
	}

	UInputAction* MakeAction(const TCHAR* Name, const TCHAR* Description)
	{
		UInputAction* Action = NewObject<UInputAction>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UInputAction::StaticClass(), Name));
		Action->ActionDescription = FText::FromString(Description);
		return Action;
	}

	FBFKeyGlyph MakeGlyph(const FKey& Key, const TCHAR* Label)
	{
		FBFKeyGlyph Glyph;
		Glyph.Key = Key;
		Glyph.Label = FText::FromString(Label);
		return Glyph;
	}

}

bool FBFPauseCanOpenTest::RunTest(const FString& Parameters)
{
	using BFPauseRules::CanOpen;

	TestTrue(TEXT("Opens in the fight with no menu"), CanOpen(EBFResultPhase::None, 0, false, false));
	TestTrue(TEXT("Opens over the victory banner"), CanOpen(EBFResultPhase::Victory, 0, false, false));
	TestFalse(TEXT("Does not open during the death sequence"), CanOpen(EBFResultPhase::Death, 0, false, false));
	TestFalse(TEXT("Does not open while the result menu waits"), CanOpen(EBFResultPhase::VictoryMenu, 0, false, false));
	TestFalse(TEXT("Does not open over the result menu"), CanOpen(EBFResultPhase::VictoryMenu, 1, false, false));
	TestFalse(TEXT("Does not open while the result menu after a death waits"), CanOpen(EBFResultPhase::DeathMenu, 0, false, false));
	TestFalse(TEXT("Does not open over the result menu after a death"), CanOpen(EBFResultPhase::DeathMenu, 1, false, false));
	TestFalse(TEXT("Does not open over another menu"), CanOpen(EBFResultPhase::None, 1, false, false));
	TestFalse(TEXT("Does not open over itself"), CanOpen(EBFResultPhase::None, 2, false, false));
	TestFalse(TEXT("Does not open a second one while the one opened at once waits, not yet active"), CanOpen(EBFResultPhase::None, 0, true, false));
	TestFalse(TEXT("Does not open while the boss intro runs"), CanOpen(EBFResultPhase::None, 0, false, true));
	return true;
}

// The pause screens close on UI.Action.Pause, whose keys live in DefaultInput.ini, and open on IA_Pause, whose keys live in IMC_Player.
// The two lists must stay the same keys, or a key would open the menu that does not close it.
bool FBFPauseActionKeysTest::RunTest(const FString& Parameters)
{
	using namespace BFPauseMenuTestData;

	const UBFInputConfig* Config = LoadObject<UBFInputConfig>(nullptr, InputConfigPath);
	const UInputMappingContext* Context = LoadObject<UInputMappingContext>(nullptr, MappingContextPath);
	if (!TestNotNull(TEXT("DA_InputConfig loads"), Config) || !TestNotNull(TEXT("IMC_Player loads"), Context))
	{
		return false;
	}
	const UInputAction* Pause = Config->FindNativeInputAction(BFGameplayTags::InputTag_Pause);
	if (!TestNotNull(TEXT("InputTag.Pause has an input action"), Pause))
	{
		return false;
	}
	TArray<FKey> PauseKeys;
	for (const FEnhancedActionKeyMapping& Mapping : Context->GetMappings())
	{
		if (Mapping.Action == Pause)
		{
			PauseKeys.AddUnique(Mapping.Key);
		}
	}
	const TArray<FKey> ResumeKeys = UIActionKeys(BFGameplayTags::UIAction_Pause);
	const auto Describe = [](TConstArrayView<FKey> Keys) { return FString::JoinBy(Keys, TEXT(", "), [](const FKey& Key) { return Key.ToString(); }); };
	TestTrue(TEXT("UI.Action.Pause is a UI input action"), UCommonUIInputSettings::Get().FindAction(FUIActionTag::ConvertChecked(BFGameplayTags::UIAction_Pause)) != nullptr);
	TestFalse(TEXT("IA_Pause has keys"), PauseKeys.IsEmpty());
	TestTrue(FString::Printf(TEXT("UI.Action.Pause has the keys of IA_Pause (UI action [%s], IA_Pause [%s])"), *Describe(ResumeKeys), *Describe(PauseKeys)),
		ResumeKeys.Num() == PauseKeys.Num() && !PauseKeys.ContainsByPredicate([&ResumeKeys](const FKey& Key) { return !ResumeKeys.Contains(Key); }));

	const TArray<FKey> BackKeys = UIActionKeys(BFGameplayTags::UIAction_Back);
	TestEqual(FString::Printf(TEXT("UI.Action.Back is the gamepad B button alone ([%s])"), *Describe(BackKeys)), BackKeys, TArray<FKey>({ EKeys::Gamepad_FaceButton_Right }));
	return true;
}

bool FBFControlsGuideRowsTest::RunTest(const FString& Parameters)
{
	using namespace BFPauseMenuTestData;

	UInputAction* Attack = MakeAction(TEXT("IA_TestAttack"), TEXT("Attack"));
	UInputAction* Move = MakeAction(TEXT("IA_TestMove"), TEXT("Move"));
	UInputAction* Unnamed = MakeAction(TEXT("IA_TestUnnamed"), TEXT(""));
	UInputMappingContext* Context = NewObject<UInputMappingContext>(GetTransientPackage());
	Context->MapKey(Attack, EKeys::LeftMouseButton);
	Context->MapKey(Move, EKeys::W);
	Context->MapKey(Attack, EKeys::Gamepad_RightShoulder);
	Context->MapKey(Move, EKeys::S);
	Context->MapKey(Move, EKeys::Gamepad_Left2D);
	Context->MapKey(Move, EKeys::W);
	Context->MapKey(Unnamed, EKeys::Gamepad_FaceButton_Bottom);

	TArray<FBFControlsGuideRow> Rows = BFControlsGuideRules::BuildRows(Context->GetMappings());
	if (!TestEqual(TEXT("One row per action of the mapping"), Rows.Num(), 3))
	{
		return false;
	}
	TestTrue(TEXT("Rows follow the order the actions first appear"), Rows[0].Action == Attack && Rows[1].Action == Move && Rows[2].Action == Unnamed);
	TestEqual(TEXT("Attack: the mouse button in the keyboard column"), Rows[0].KeyboardKeys, TArray<FKey>({ EKeys::LeftMouseButton }));
	TestEqual(TEXT("Attack: the shoulder button in the gamepad column"), Rows[0].GamepadKeys, TArray<FKey>({ EKeys::Gamepad_RightShoulder }));
	TestEqual(TEXT("Move: W and S once each"), Rows[1].KeyboardKeys, TArray<FKey>({ EKeys::W, EKeys::S }));
	TestEqual(TEXT("Move: the left stick"), Rows[1].GamepadKeys, TArray<FKey>({ EKeys::Gamepad_Left2D }));
	TestEqual(TEXT("A named action shows its description"), BFControlsGuideRules::GetActionName(*Attack).ToString(), FString(TEXT("Attack")));
	TestEqual(TEXT("An action with no description shows its asset name"), BFControlsGuideRules::GetActionName(*Unnamed).ToString(), Unnamed->GetName());

	// Changing a key in the mapping changes the guide.
	Context->UnmapKey(Attack, EKeys::Gamepad_RightShoulder);
	Context->MapKey(Attack, EKeys::Gamepad_RightTrigger);
	Rows = BFControlsGuideRules::BuildRows(Context->GetMappings());
	TestEqual(TEXT("After the remap: the attack's gamepad button is the trigger"), Rows[0].GamepadKeys, TArray<FKey>({ EKeys::Gamepad_RightTrigger }));
	Context->UnmapAllKeysFromAction(Unnamed);
	TestEqual(TEXT("An action taken out of the mapping leaves the guide"), BFControlsGuideRules::BuildRows(Context->GetMappings()).Num(), 2);

	Context->MapKey(Attack, EKeys::E);
	Context->MapKey(Attack, EKeys::Gamepad_DPad_Up);
	const auto Find = [Context](const UInputAction& Action, bool bGamepad) { return BFControlsGuideRules::FindKey(Context->GetMappings(), Action, bGamepad); };
	TestEqual(TEXT("The first keyboard key, with a mouse button counted as the keyboard's"), Find(*Attack, false), EKeys::LeftMouseButton);
	TestEqual(TEXT("The first gamepad button"), Find(*Attack, true), EKeys::Gamepad_RightTrigger);
	Context->UnmapKey(Move, EKeys::Gamepad_Left2D);
	TestFalse(TEXT("An action without a gamepad button has no key there"), Find(*Move, true).IsValid());

	// Spec Q-015 AC2 and Q-018 AC1: keyboard and mouse keys are written as text with a separator between them; pictures carry gamepad buttons only.
	const TArray<FBFKeyGlyph> Table = { MakeGlyph(EKeys::LeftMouseButton, TEXT("Mouse L")), MakeGlyph(EKeys::Gamepad_RightTrigger, TEXT("RT")) };
	FSlateBrush KeyboardBrush;
	KeyboardBrush.ImageSize = FVector2D(10.f, 10.f);
	FSlateBrush GamepadBrush;
	GamepadBrush.ImageSize = FVector2D(20.f, 20.f);
	const auto Glyph = [&](const FKey& Key) { return BFControlsGuideRules::GetGlyph(Key, Table, KeyboardBrush, GamepadBrush); };
	const FBFKeyGlyph Mouse = Glyph(EKeys::LeftMouseButton);
	const FBFKeyGlyph Keyboard = Glyph(EKeys::E);
	const FBFKeyGlyph Listed = Glyph(EKeys::Gamepad_RightTrigger);
	const FBFKeyGlyph Unlisted = Glyph(EKeys::Gamepad_DPad_Up);
	TestEqual(TEXT("A key of the table has the table's label"), Mouse.Label.ToString(), FString(TEXT("Mouse L")));
	TestEqual(TEXT("A keyboard key the table lacks has the engine's name"), Keyboard.Label.ToString(), EKeys::E.GetDisplayName(false).ToString());
	TestEqual(TEXT("A gamepad button the table lacks has the engine's name"), Unlisted.Label.ToString(), EKeys::Gamepad_DPad_Up.GetDisplayName(false).ToString());
	TestEqual(TEXT("A keyboard key the table lacks draws on the keyboard brush"), static_cast<double>(Keyboard.Brush.ImageSize.X), 10.0, 0.001);
	TestEqual(TEXT("A gamepad button the table lacks draws on the gamepad brush"), static_cast<double>(Unlisted.Brush.ImageSize.X), 20.0, 0.001);
	TestTrue(TEXT("Mouse and keyboard keys are text, with no key cap"), Mouse.bTextOnly && Keyboard.bTextOnly);
	TestTrue(TEXT("Gamepad buttons are on their pictures"), !Listed.bTextOnly && !Unlisted.bTextOnly);
	TestTrue(TEXT("A separator between two keys written as text"), BFControlsGuideRules::SeparatesKeys(Mouse, Keyboard));
	TestFalse(TEXT("No separator between two pictures"), BFControlsGuideRules::SeparatesKeys(Listed, Unlisted));
	TestFalse(TEXT("No separator between text and a picture"), BFControlsGuideRules::SeparatesKeys(Mouse, Listed) || BFControlsGuideRules::SeparatesKeys(Listed, Mouse));
	return true;
}

#endif
