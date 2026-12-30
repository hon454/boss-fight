#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFUITextFontsTest, "BossFight.UI.Text.Fonts",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFUITextTestData
{
	const TCHAR* TitleSettingsPath = TEXT("/Game/_BossFight/UI/Title/DA_TitleScreen.DA_TitleScreen");
	const TCHAR* PauseSettingsPath = TEXT("/Game/_BossFight/UI/Pause/DA_PauseMenu.DA_PauseMenu");
	const TCHAR* ResultSettingsPath = TEXT("/Game/_BossFight/UI/Result/DA_ResultScreen.DA_ResultScreen");
	const TCHAR* MappingContextPath = TEXT("/Game/_BossFight/Input/IMC_Player.IMC_Player");
	const TCHAR* KitFontFolder = TEXT("/Game/_ThirdParty/DarkFantasyUI/Fonts/");
	const TCHAR* WidgetFolders[] = { TEXT("/Game/_BossFight/UI/Title/"), TEXT("/Game/_BossFight/UI/Pause/"), TEXT("/Game/_BossFight/UI/Result/"),
		TEXT("/Game/_BossFight/UI/Intro/") };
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

// A gamepad key without a picture of its own shows the fallback button, and an action without a description shows its asset's name. Both
// look like a finished guide.
bool FBFUITextLabelsTest::RunTest(const FString& Parameters)
{
	using namespace BFUITextTestData;

	const UBFTitleSettings* Title = LoadObject<UBFTitleSettings>(nullptr, TitleSettingsPath);
	const UBFPauseMenuSettings* Pause = LoadObject<UBFPauseMenuSettings>(nullptr, PauseSettingsPath);
	const UBFResultSettings* Result = LoadObject<UBFResultSettings>(nullptr, ResultSettingsPath);
	const UInputMappingContext* Context = LoadObject<UInputMappingContext>(nullptr, MappingContextPath);
	if (!TestNotNull(TEXT("DA_TitleScreen loads"), Title) || !TestNotNull(TEXT("DA_PauseMenu loads"), Pause) || !TestNotNull(TEXT("DA_ResultScreen loads"), Result)
		|| !TestNotNull(TEXT("IMC_Player loads"), Context))
	{
		return false;
	}
	const auto TestText = [this](const FString& Name, const FText& Text)
	{
		TestTrue(FString::Printf(TEXT("%s is written, with no Hangul ('%s')"), *Name, *Text.ToString()), !Text.IsEmpty() && !HasHangul(Text.ToString()));
	};
	for (const UObject* Settings : { static_cast<const UObject*>(Title), static_cast<const UObject*>(Pause), static_cast<const UObject*>(Result) })
	{
		for (TFieldIterator<FTextProperty> It(Settings->GetClass()); It; ++It)
		{
			TestText(FString::Printf(TEXT("%s.%s"), *Settings->GetName(), *It->GetName()), It->GetPropertyValue_InContainer(Settings));
		}
	}
	TestText(TEXT("The death banner"), Result->DeathBanner.Text);
	TestText(TEXT("The victory banner"), Result->VictoryBanner.Text);
	for (const FBFControlsGuideRow& Row : BFControlsGuideRules::BuildRows(Context->GetMappings()))
	{
		const FString Name = Row.Action->GetName();
		TestText(Name + TEXT("'s description"), Row.Action->ActionDescription);
		for (const FKey& Key : Row.KeyboardKeys)
		{
			TestText(FString::Printf(TEXT("%s of %s"), *Key.ToString(), *Name), BFControlsGuideRules::GetGlyph(Key, Pause->KeyGlyphs, Pause->KeyboardKeyBrush, Pause->GamepadKeyBrush).Label);
		}
		for (const FKey& Key : Row.GamepadKeys)
		{
			const FBFKeyGlyph* Glyph = Pause->KeyGlyphs.FindByPredicate([&Key](const FBFKeyGlyph& Entry) { return Entry.Key == Key; });
			if (TestTrue(FString::Printf(TEXT("%s of %s has a picture of its own"), *Key.ToString(), *Name), Glyph && Glyph->Brush.GetResourceObject()))
			{
				TestText(FString::Printf(TEXT("%s of %s"), *Key.ToString(), *Name), Glyph->Label);
			}
		}
	}
	return true;
}

// AC1: every text block of the title, pause and result widgets, and the result banners, use an EB Garamond font of the UI kit.
bool FBFUITextFontsTest::RunTest(const FString& Parameters)
{
	using namespace BFUITextTestData;

	for (const TCHAR* Folder : WidgetFolders)
	{
		FString Directory;
		if (!TestTrue(FString::Printf(TEXT("%s is a content folder"), Folder), FPackageName::TryConvertLongPackageNameToFilename(FString(Folder), Directory)))
		{
			continue;
		}
		int32 TextBlocks = 0;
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
			Class->GetWidgetTreeArchetype()->ForEachWidget([this, &Name, &TextBlocks](UWidget* Widget)
			{
				if (const UTextBlock* Text = Cast<UTextBlock>(Widget))
				{
					++TextBlocks;
					TestTrue(FString::Printf(TEXT("%s.%s uses an EB Garamond font of the kit (%s)"), *Name, *Text->GetName(), *FontName(Text->GetFont())), IsKitFont(Text->GetFont()));
				}
			});
		}
		TestTrue(FString::Printf(TEXT("%s has text blocks"), Folder), TextBlocks > 0);
	}
	const UBFResultSettings* Result = LoadObject<UBFResultSettings>(nullptr, ResultSettingsPath);
	if (TestNotNull(TEXT("DA_ResultScreen loads"), Result))
	{
		TestTrue(FString::Printf(TEXT("The death banner uses an EB Garamond font of the kit (%s)"), *FontName(Result->DeathBanner.Font)), IsKitFont(Result->DeathBanner.Font));
		TestTrue(FString::Printf(TEXT("The victory banner uses an EB Garamond font of the kit (%s)"), *FontName(Result->VictoryBanner.Font)), IsKitFont(Result->VictoryBanner.Font));
	}
	return true;
}

#endif
