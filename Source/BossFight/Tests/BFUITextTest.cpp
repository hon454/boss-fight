#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Algo/Find.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "HAL/FileManager.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UI/BFControlsGuideRules.h"
#include "UI/BFPauseMenuSettings.h"
#include "UI/BFResultSettings.h"
#include "UI/BFTitleSettings.h"

// Spec Q-015: every text of the title screen, the pause menu with its controls guide and the result screens is English, and drawn in
// the UI kit's EB Garamond (docs/game-rules.md "UI").
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFUITextLabelsTest, "BossFight.UI.Text.Labels",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFUITextControlsGuideTest, "BossFight.UI.Text.ControlsGuide",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFUITextFontsTest, "BossFight.UI.Text.Fonts",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFUITextTestData
{
	const TCHAR* TitleSettingsPath = TEXT("/Game/_BossFight/UI/Title/DA_TitleScreen.DA_TitleScreen");
	const TCHAR* PauseSettingsPath = TEXT("/Game/_BossFight/UI/Pause/DA_PauseMenu.DA_PauseMenu");
	const TCHAR* ResultSettingsPath = TEXT("/Game/_BossFight/UI/Result/DA_ResultScreen.DA_ResultScreen");
	const TCHAR* MappingContextPath = TEXT("/Game/_BossFight/Input/IMC_Player.IMC_Player");
	const TCHAR* KitFontFolder = TEXT("/Game/Fab/DarkFantasyUI/Fonts/");
	const TCHAR* WidgetFolders[] = { TEXT("/Game/_BossFight/UI/Title/"), TEXT("/Game/_BossFight/UI/Pause/"), TEXT("/Game/_BossFight/UI/Result/"),
		TEXT("/Game/_BossFight/UI/Intro/") };
	// The widgets that draw text. A widget found in the folders but missing here is checked too; one listed here but missing fails.
	const TCHAR* TextWidgets[] = { TEXT("WBP_TitleButton"), TEXT("WBP_TitleScreen"), TEXT("WBP_PauseButton"), TEXT("WBP_PauseBackButton"), TEXT("WBP_PauseMenu"),
		TEXT("WBP_ControlsGuide"), TEXT("WBP_ControlsGuideRow"), TEXT("WBP_KeyGlyph"), TEXT("WBP_KeyText"), TEXT("WBP_ResultButton"), TEXT("WBP_ResultBanner"),
		TEXT("WBP_ResultMenu"), TEXT("WBP_IntroSkip") };

	struct FExpected
	{
		const TCHAR* Name;
		const TCHAR* Text;
	};

	// The controls guide's name of every action of IMC_Player.
	const FExpected ActionNames[] = {
		{ TEXT("IA_AttackLight"), TEXT("Light Attack") },
		{ TEXT("IA_Move"), TEXT("Move") },
		{ TEXT("IA_Look"), TEXT("Camera (Stick)") },
		{ TEXT("IA_MouseLook"), TEXT("Camera (Mouse)") },
		{ TEXT("IA_Dodge"), TEXT("Roll (Hold: Sprint)") },
		{ TEXT("IA_LockOn"), TEXT("Lock On") },
		{ TEXT("IA_Walk"), TEXT("Walk") },
		{ TEXT("IA_Guard"), TEXT("Guard") },
		{ TEXT("IA_Flask"), TEXT("Flask") },
		{ TEXT("IA_Pause"), TEXT("Pause") },
	};

	struct FExpectedKey
	{
		FKey Key;
		const TCHAR* Label;
	};

	bool HasHangul(const FString& Text)
	{
		for (const TCHAR Character : Text)
		{
			if ((Character >= 0xAC00 && Character <= 0xD7A3) || (Character >= 0x1100 && Character <= 0x11FF) || (Character >= 0x3130 && Character <= 0x318F))
			{
				return true;
			}
		}
		return false;
	}

	bool IsKitFont(const FSlateFontInfo& Font)
	{
		return Font.FontObject && Font.FontObject->GetPathName().StartsWith(KitFontFolder);
	}

	FString FontName(const FSlateFontInfo& Font)
	{
		return Font.FontObject ? Font.FontObject->GetPathName() : FString(TEXT("none"));
	}
}

bool FBFUITextLabelsTest::RunTest(const FString& Parameters)
{
	using namespace BFUITextTestData;

	const UBFTitleSettings* Title = LoadObject<UBFTitleSettings>(nullptr, TitleSettingsPath);
	const UBFPauseMenuSettings* Pause = LoadObject<UBFPauseMenuSettings>(nullptr, PauseSettingsPath);
	const UBFResultSettings* Result = LoadObject<UBFResultSettings>(nullptr, ResultSettingsPath);
	if (!TestNotNull(TEXT("DA_TitleScreen loads"), Title) || !TestNotNull(TEXT("DA_PauseMenu loads"), Pause) || !TestNotNull(TEXT("DA_ResultScreen loads"), Result))
	{
		return false;
	}
	const TPair<const TCHAR*, const FText*> Labels[] = {
		{ TEXT("Start"), &Title->StartLabel },
		{ TEXT("Quit"), &Title->QuitLabel },
		{ TEXT("Paused"), &Pause->MenuTitle },
		{ TEXT("Continue"), &Pause->ContinueLabel },
		{ TEXT("Restart"), &Pause->RestartLabel },
		{ TEXT("Controls"), &Pause->ControlsLabel },
		{ TEXT("Return to Title"), &Pause->TitleLabel },
		{ TEXT("Controls"), &Pause->ControlsTitle },
		{ TEXT("Action"), &Pause->ActionHeader },
		{ TEXT("Keyboard & Mouse"), &Pause->KeyboardHeader },
		{ TEXT("Gamepad"), &Pause->GamepadHeader },
		{ TEXT("Back"), &Pause->BackLabel },
		{ TEXT("Choose where to go"), &Result->PromptText },
		{ TEXT("Restart"), &Result->RetryLabel },
		{ TEXT("Return to Title"), &Result->TitleLabel },
		{ TEXT("YOU DIED"), &Result->DeathBanner.Text },
		{ TEXT("VICTORY ACHIEVED"), &Result->VictoryBanner.Text },
	};
	for (const TPair<const TCHAR*, const FText*>& Label : Labels)
	{
		TestEqual(FString::Printf(TEXT("The label '%s'"), Label.Key), Label.Value->ToString(), FString(Label.Key));
	}
	for (const FBFKeyGlyph& Glyph : Pause->KeyGlyphs)
	{
		TestFalse(FString::Printf(TEXT("The label '%s' of %s has no Hangul"), *Glyph.Label.ToString(), *Glyph.Key.ToString()), HasHangul(Glyph.Label.ToString()));
	}
	return true;
}

// AC2: the guide's action names and mouse keys are English, and come from the mapping (the input actions' descriptions and the key
// table), not from the widgets. Spec Q-018 AC1: keyboard keys are written as text too, labelled by the table or the engine. Spec Q-020 AC1:
// the mouse buttons are named in full, with Button.
bool FBFUITextControlsGuideTest::RunTest(const FString& Parameters)
{
	using namespace BFUITextTestData;

	const UBFPauseMenuSettings* Pause = LoadObject<UBFPauseMenuSettings>(nullptr, PauseSettingsPath);
	const UInputMappingContext* Context = LoadObject<UInputMappingContext>(nullptr, MappingContextPath);
	if (!TestNotNull(TEXT("DA_PauseMenu loads"), Pause) || !TestNotNull(TEXT("IMC_Player loads"), Context))
	{
		return false;
	}
	const TArray<FBFControlsGuideRow> Rows = BFControlsGuideRules::BuildRows(Context->GetMappings());
	TestEqual(TEXT("IMC_Player has the actions the guide names"), Rows.Num(), static_cast<int32>(UE_ARRAY_COUNT(ActionNames)));
	for (const FBFControlsGuideRow& Row : Rows)
	{
		const FString Name = Row.Action->GetName();
		const FExpected* Want = Algo::FindByPredicate(ActionNames, [&Name](const FExpected& Each) { return Name == Each.Name; });
		if (TestNotNull(*FString::Printf(TEXT("%s has an English name in the spec"), *Name), Want))
		{
			TestEqual(FString::Printf(TEXT("The guide's name of %s"), *Name), BFControlsGuideRules::GetActionName(*Row.Action).ToString(), FString(Want->Text));
		}
	}

	const FExpectedKey TextKeys[] = {
		{ EKeys::LeftMouseButton, TEXT("Left Mouse Button") },
		{ EKeys::RightMouseButton, TEXT("Right Mouse Button") },
		{ EKeys::Mouse2D, TEXT("Mouse Move") },
		{ EKeys::MiddleMouseButton, TEXT("Middle Mouse Button") },
		{ EKeys::W, TEXT("W") },
		{ EKeys::Q, TEXT("Q") },
		{ EKeys::R, TEXT("R") },
		{ EKeys::SpaceBar, TEXT("Space") },
		{ EKeys::LeftAlt, TEXT("Alt") },
		{ EKeys::Escape, TEXT("Esc") },
	};
	for (const FExpectedKey& Want : TextKeys)
	{
		const FBFKeyGlyph Glyph = BFControlsGuideRules::GetGlyph(Want.Key, Pause->KeyGlyphs, Pause->KeyboardKeyBrush, Pause->GamepadKeyBrush);
		TestEqual(FString::Printf(TEXT("The label of %s"), *Want.Key.ToString()), Glyph.Label.ToString(), FString(Want.Label));
		TestTrue(FString::Printf(TEXT("%s is written as text, with no key cap"), *Want.Key.ToString()), Glyph.bTextOnly);
	}
	for (const FBFControlsGuideRow& Row : Rows)
	{
		for (const FKey& Key : Row.KeyboardKeys)
		{
			const FBFKeyGlyph Glyph = BFControlsGuideRules::GetGlyph(Key, Pause->KeyGlyphs, Pause->KeyboardKeyBrush, Pause->GamepadKeyBrush);
			TestTrue(FString::Printf(TEXT("%s of %s is written as text, with no key cap"), *Key.ToString(), *Row.Action->GetName()), Glyph.bTextOnly);
			TestFalse(FString::Printf(TEXT("%s of %s has a label with no Hangul ('%s')"), *Key.ToString(), *Row.Action->GetName(), *Glyph.Label.ToString()),
				Glyph.Label.IsEmpty() || HasHangul(Glyph.Label.ToString()));
		}
	}
	return true;
}

// AC1: every text block of the title, pause and result widgets, and the result banners, use an EB Garamond font of the UI kit.
bool FBFUITextFontsTest::RunTest(const FString& Parameters)
{
	using namespace BFUITextTestData;

	TArray<FString> Checked;
	int32 TextBlocks = 0;
	for (const TCHAR* Folder : WidgetFolders)
	{
		FString Directory;
		if (!TestTrue(FString::Printf(TEXT("%s is a content folder"), Folder), FPackageName::TryConvertLongPackageNameToFilename(FString(Folder), Directory)))
		{
			continue;
		}
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *(Directory / TEXT("WBP_*.uasset")), true, false);
		for (const FString& File : Files)
		{
			const FString Name = FPaths::GetBaseFilename(File);
			const FString ClassPath = FString::Printf(TEXT("%s%s.%s_C"), Folder, *Name, *Name);
			const UWidgetBlueprintGeneratedClass* Class = LoadObject<UWidgetBlueprintGeneratedClass>(nullptr, *ClassPath);
			if (!TestNotNull(*FString::Printf(TEXT("%s loads"), *ClassPath), Class) || !TestNotNull(*FString::Printf(TEXT("%s has a widget tree"), *Name), Class->GetWidgetTreeArchetype()))
			{
				continue;
			}
			Checked.Add(Name);
			Class->GetWidgetTreeArchetype()->ForEachWidget([this, &Name, &TextBlocks](UWidget* Widget)
			{
				if (const UTextBlock* Text = Cast<UTextBlock>(Widget))
				{
					++TextBlocks;
					TestTrue(FString::Printf(TEXT("%s.%s uses an EB Garamond font of the kit (%s)"), *Name, *Text->GetName(), *FontName(Text->GetFont())), IsKitFont(Text->GetFont()));
				}
			});
		}
	}
	for (const TCHAR* Name : TextWidgets)
	{
		TestTrue(FString::Printf(TEXT("%s was checked"), Name), Checked.Contains(Name));
	}
	TestTrue(FString::Printf(TEXT("Text blocks were found (%d)"), TextBlocks), TextBlocks >= static_cast<int32>(UE_ARRAY_COUNT(TextWidgets)));

	const UBFResultSettings* Result = LoadObject<UBFResultSettings>(nullptr, ResultSettingsPath);
	if (TestNotNull(TEXT("DA_ResultScreen loads"), Result))
	{
		TestTrue(FString::Printf(TEXT("The death banner uses an EB Garamond font of the kit (%s)"), *FontName(Result->DeathBanner.Font)), IsKitFont(Result->DeathBanner.Font));
		TestTrue(FString::Printf(TEXT("The victory banner uses an EB Garamond font of the kit (%s)"), *FontName(Result->VictoryBanner.Font)), IsKitFont(Result->VictoryBanner.Font));
	}
	return true;
}

#endif
