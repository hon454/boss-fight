#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFGameplayTags.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Input/BFInputConfig.h"
#include "Input/CommonUIInputSettings.h"
#include "UI/BFControlsGuideRules.h"
#include "UI/BFPauseMenuSettings.h"
#include "UI/BFPauseRules.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPauseCanOpenTest, "BossFight.UI.Pause.Rules.CanOpen",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPauseActionKeysTest, "BossFight.UI.Pause.ActionKeys",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFControlsGuideRowsTest, "BossFight.UI.Pause.ControlsGuide.Rows",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFControlsGuideGlyphTest, "BossFight.UI.Pause.ControlsGuide.Glyphs",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFControlsGuideFindKeyTest, "BossFight.UI.Pause.ControlsGuide.FindKey",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPauseSettingsAssetTest, "BossFight.UI.Pause.SettingsAsset",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFPauseMenuTestData
{
	const TCHAR* SettingsPath = TEXT("/Game/_BossFight/UI/Pause/DA_PauseMenu.DA_PauseMenu");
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

	TArray<FString> Labels(TConstArrayView<FBFKeyGlyph> Glyphs)
	{
		TArray<FString> Out;
		for (const FBFKeyGlyph& Glyph : Glyphs)
		{
			Out.Add(Glyph.Label.ToString());
		}
		return Out;
	}

	// The Xbox labels the guide must show for the gamepad buttons the spec names (Q-007, unconfirmed premises).
	struct FXboxLabel
	{
		FKey Key;
		const TCHAR* Label;
	};

	const FXboxLabel XboxLabels[] = {
		{ EKeys::Gamepad_FaceButton_Bottom, TEXT("A") },
		{ EKeys::Gamepad_FaceButton_Right, TEXT("B") },
		{ EKeys::Gamepad_FaceButton_Left, TEXT("X") },
		{ EKeys::Gamepad_FaceButton_Top, TEXT("Y") },
		{ EKeys::Gamepad_LeftShoulder, TEXT("LB") },
		{ EKeys::Gamepad_RightShoulder, TEXT("RB") },
		{ EKeys::Gamepad_LeftTrigger, TEXT("LT") },
		{ EKeys::Gamepad_RightTrigger, TEXT("RT") },
	};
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
	return true;
}

bool FBFControlsGuideGlyphTest::RunTest(const FString& Parameters)
{
	using namespace BFPauseMenuTestData;

	UInputAction* Attack = MakeAction(TEXT("IA_TestAttack"), TEXT("Attack"));
	UInputMappingContext* Context = NewObject<UInputMappingContext>(GetTransientPackage());
	Context->MapKey(Attack, EKeys::LeftMouseButton);
	Context->MapKey(Attack, EKeys::E);
	Context->MapKey(Attack, EKeys::Gamepad_RightShoulder);
	Context->MapKey(Attack, EKeys::Gamepad_DPad_Up);
	const TArray<FBFKeyGlyph> Table = { MakeGlyph(EKeys::LeftMouseButton, TEXT("Mouse L")), MakeGlyph(EKeys::Gamepad_RightShoulder, TEXT("RB")) };
	FSlateBrush KeyboardBrush;
	KeyboardBrush.ImageSize = FVector2D(10.f, 10.f);
	FSlateBrush GamepadBrush;
	GamepadBrush.ImageSize = FVector2D(20.f, 20.f);

	const TArray<FBFControlsGuideRowView> Views = BFControlsGuideRules::BuildRowViews(Context->GetMappings(), Table, KeyboardBrush, GamepadBrush);
	if (!TestEqual(TEXT("One row"), Views.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("Row name"), Views[0].ActionName.ToString(), FString(TEXT("Attack")));
	TestEqual(TEXT("Keyboard labels: the table's, then the engine's"), Labels(Views[0].KeyboardKeys), TArray<FString>({ TEXT("Mouse L"), EKeys::E.GetDisplayName(false).ToString() }));
	TestEqual(TEXT("Gamepad labels: the table's, then the engine's"), Labels(Views[0].GamepadKeys),
		TArray<FString>({ TEXT("RB"), EKeys::Gamepad_DPad_Up.GetDisplayName(false).ToString() }));
	TestEqual(TEXT("A keyboard key the table lacks draws on the keyboard brush"), static_cast<double>(Views[0].KeyboardKeys[1].Brush.ImageSize.X), 10.0, 0.001);
	TestEqual(TEXT("A gamepad button the table lacks draws on the gamepad brush"), static_cast<double>(Views[0].GamepadKeys[1].Brush.ImageSize.X), 20.0, 0.001);

	// Spec Q-015 AC2 and Q-018 AC1: keyboard and mouse keys are written as text with no key cap; pictures carry gamepad buttons only.
	TestTrue(TEXT("A mouse button the table lists is text"), Views[0].KeyboardKeys[0].bTextOnly);
	TestTrue(TEXT("A keyboard key the table lacks is text, with no key cap"), Views[0].KeyboardKeys[1].bTextOnly);
	TestFalse(TEXT("A gamepad button the table lists is on its picture"), Views[0].GamepadKeys[0].bTextOnly);
	TestFalse(TEXT("A gamepad button the table lacks is on its picture"), Views[0].GamepadKeys[1].bTextOnly);
	for (const FKey& Mouse : { EKeys::RightMouseButton, EKeys::MiddleMouseButton, EKeys::Mouse2D, EKeys::MouseX, EKeys::MouseWheelAxis, EKeys::MouseScrollUp })
	{
		TestTrue(FString::Printf(TEXT("%s, which the table lacks, is text"), *Mouse.ToString()),
			BFControlsGuideRules::GetGlyph(Mouse, Table, KeyboardBrush, GamepadBrush).bTextOnly);
	}
	for (const FKey& Keyboard : { EKeys::W, EKeys::S, EKeys::A, EKeys::D, EKeys::Q, EKeys::R, EKeys::SpaceBar, EKeys::LeftAlt, EKeys::Escape })
	{
		TestTrue(FString::Printf(TEXT("%s is text, with no key cap"), *Keyboard.ToString()), BFControlsGuideRules::GetGlyph(Keyboard, Table, KeyboardBrush, GamepadBrush).bTextOnly);
	}
	for (const FKey& Gamepad : { EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_Left2D, EKeys::Gamepad_LeftTrigger, EKeys::Gamepad_Special_Right })
	{
		TestFalse(FString::Printf(TEXT("%s is on its picture"), *Gamepad.ToString()), BFControlsGuideRules::GetGlyph(Gamepad, Table, KeyboardBrush, GamepadBrush).bTextOnly);
	}

	// Spec Q-018 AC1: two keys written as text have a separator between them; pictures do not.
	TestTrue(TEXT("A separator between the mouse button and the keyboard key"), BFControlsGuideRules::SeparatesKeys(Views[0].KeyboardKeys[0], Views[0].KeyboardKeys[1]));
	TestFalse(TEXT("No separator between two gamepad buttons"), BFControlsGuideRules::SeparatesKeys(Views[0].GamepadKeys[0], Views[0].GamepadKeys[1]));
	TestFalse(TEXT("No separator between text and a picture"), BFControlsGuideRules::SeparatesKeys(Views[0].KeyboardKeys[0], Views[0].GamepadKeys[0]));
	TestFalse(TEXT("No separator between a picture and text"), BFControlsGuideRules::SeparatesKeys(Views[0].GamepadKeys[0], Views[0].KeyboardKeys[0]));
	return true;
}

bool FBFControlsGuideFindKeyTest::RunTest(const FString& Parameters)
{
	using namespace BFPauseMenuTestData;

	UInputAction* Pause = MakeAction(TEXT("IA_TestPause"), TEXT("Pause"));
	UInputAction* Attack = MakeAction(TEXT("IA_TestAttack"), TEXT("Attack"));
	UInputMappingContext* Context = NewObject<UInputMappingContext>(GetTransientPackage());
	Context->MapKey(Attack, EKeys::LeftMouseButton);
	Context->MapKey(Pause, EKeys::Gamepad_Special_Right);
	Context->MapKey(Pause, EKeys::Escape);
	Context->MapKey(Pause, EKeys::P);
	const auto Find = [Context](const UInputAction& Action, bool bGamepad) { return BFControlsGuideRules::FindKey(Context->GetMappings(), Action, bGamepad); };
	TestEqual(TEXT("The first keyboard key"), Find(*Pause, false), EKeys::Escape);
	TestEqual(TEXT("The gamepad button"), Find(*Pause, true), EKeys::Gamepad_Special_Right);
	TestEqual(TEXT("A mouse button counts as the keyboard's"), Find(*Attack, false), EKeys::LeftMouseButton);
	TestFalse(TEXT("An action without a gamepad button has no key there"), Find(*Attack, true).IsValid());
	return true;
}

// The real assets: DA_PauseMenu has every text, Xbox labels for the gamepad, and a glyph for every key of IMC_Player; every action of
// IMC_Player has a name.
bool FBFPauseSettingsAssetTest::RunTest(const FString& Parameters)
{
	using namespace BFPauseMenuTestData;

	const UBFPauseMenuSettings* Settings = LoadObject<UBFPauseMenuSettings>(nullptr, SettingsPath);
	const UInputMappingContext* Context = LoadObject<UInputMappingContext>(nullptr, MappingContextPath);
	if (!TestNotNull(TEXT("DA_PauseMenu loads"), Settings) || !TestNotNull(TEXT("IMC_Player loads"), Context))
	{
		return false;
	}
	const TPair<const TCHAR*, const FText*> Texts[] = {
		{ TEXT("MenuTitle"), &Settings->MenuTitle }, { TEXT("ContinueLabel"), &Settings->ContinueLabel }, { TEXT("RestartLabel"), &Settings->RestartLabel },
		{ TEXT("ControlsLabel"), &Settings->ControlsLabel }, { TEXT("TitleLabel"), &Settings->TitleLabel }, { TEXT("ControlsTitle"), &Settings->ControlsTitle },
		{ TEXT("ActionHeader"), &Settings->ActionHeader }, { TEXT("KeyboardHeader"), &Settings->KeyboardHeader }, { TEXT("GamepadHeader"), &Settings->GamepadHeader },
		{ TEXT("BackLabel"), &Settings->BackLabel } };
	for (const TPair<const TCHAR*, const FText*>& Text : Texts)
	{
		TestFalse(FString::Printf(TEXT("%s is set"), Text.Key), Text.Value->IsEmpty());
	}
	for (const FXboxLabel& Xbox : XboxLabels)
	{
		const FBFKeyGlyph* Glyph = Settings->KeyGlyphs.FindByPredicate([&Xbox](const FBFKeyGlyph& Entry) { return Entry.Key == Xbox.Key; });
		TestTrue(FString::Printf(TEXT("%s shows the Xbox label %s"), *Xbox.Key.ToString(), Xbox.Label), Glyph && Glyph->Label.ToString() == Xbox.Label);
		TestTrue(FString::Printf(TEXT("%s has a picture"), *Xbox.Key.ToString()), Glyph && Glyph->Brush.GetResourceObject() != nullptr);
	}
	TestNotNull(TEXT("The keyboard fallback brush has a picture"), Settings->KeyboardKeyBrush.GetResourceObject());
	TestNotNull(TEXT("The gamepad fallback brush has a picture"), Settings->GamepadKeyBrush.GetResourceObject());

	for (const FBFControlsGuideRow& Row : BFControlsGuideRules::BuildRows(Context->GetMappings()))
	{
		TestFalse(FString::Printf(TEXT("%s has a description for the guide"), *Row.Action->GetName()), Row.Action->ActionDescription.IsEmpty());
		for (const FKey& Key : Row.GamepadKeys)
		{
			TestTrue(FString::Printf(TEXT("%s of %s has a glyph in DA_PauseMenu"), *Key.ToString(), *Row.Action->GetName()),
				Settings->KeyGlyphs.ContainsByPredicate([&Key](const FBFKeyGlyph& Glyph) { return Glyph.Key == Key; }));
		}
	}
	return true;
}

#endif
