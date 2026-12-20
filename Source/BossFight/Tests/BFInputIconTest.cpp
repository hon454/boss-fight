#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"
#include "UI/BFControlsGuideRules.h"
#include "UI/BFPauseMenuSettings.h"

// Spec Q-017: the input icons cut from sheet A are UI textures with alpha, and the controls guide draws the gamepad buttons, the mouse
// keys and the keyboard key cap with them.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputIconTexturesTest, "BossFight.UI.Icons.Input.Textures",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputIconGlyphsTest, "BossFight.UI.Pause.ControlsGuide.InputIcons",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFInputIconTestData
{
	const TCHAR* SettingsPath = TEXT("/Game/_BossFight/UI/Pause/DA_PauseMenu.DA_PauseMenu");
	const TCHAR* IconFolder = TEXT("/Game/_BossFight/UI/Icons/Input/");

	const TCHAR* IconNames[] = {
		TEXT("A"), TEXT("B"), TEXT("X"), TEXT("Y"), TEXT("Menu"),
		TEXT("LB"), TEXT("RB"), TEXT("LT"), TEXT("RT"), TEXT("View"),
		TEXT("LeftStick"), TEXT("RightStick"), TEXT("LeftStickPress"), TEXT("RightStickPress"),
		TEXT("DPadUp"), TEXT("DPadDown"), TEXT("DPadLeft"), TEXT("DPadRight"),
		TEXT("MouseLeft"), TEXT("MouseRight"), TEXT("MouseMove"), TEXT("MouseWheel"), TEXT("KeyCap"),
	};

	struct FExpectedIcon
	{
		FKey Key;
		const TCHAR* Icon;
		bool bLabelOnIcon;
	};

	// Each key the sheet has an icon for, and whether the guide writes its label on the icon: letters go on the blank bases (AC2), the
	// pictures that already say which key they are carry none. The d-pad has one texture per direction with only that arrow white.
	const FExpectedIcon ExpectedIcons[] = {
		{ EKeys::Gamepad_FaceButton_Bottom, TEXT("A"), true },
		{ EKeys::Gamepad_FaceButton_Right, TEXT("B"), true },
		{ EKeys::Gamepad_FaceButton_Left, TEXT("X"), true },
		{ EKeys::Gamepad_FaceButton_Top, TEXT("Y"), true },
		{ EKeys::Gamepad_LeftShoulder, TEXT("LB"), true },
		{ EKeys::Gamepad_RightShoulder, TEXT("RB"), true },
		{ EKeys::Gamepad_LeftTrigger, TEXT("LT"), true },
		{ EKeys::Gamepad_RightTrigger, TEXT("RT"), true },
		{ EKeys::Gamepad_LeftThumbstick, TEXT("LeftStickPress"), true },
		{ EKeys::Gamepad_RightThumbstick, TEXT("RightStickPress"), true },
		{ EKeys::Gamepad_Left2D, TEXT("LeftStick"), true },
		{ EKeys::Gamepad_Right2D, TEXT("RightStick"), true },
		{ EKeys::Gamepad_Special_Right, TEXT("Menu"), false },
		{ EKeys::Gamepad_Special_Left, TEXT("View"), false },
		{ EKeys::Gamepad_DPad_Up, TEXT("DPadUp"), false },
		{ EKeys::Gamepad_DPad_Down, TEXT("DPadDown"), false },
		{ EKeys::Gamepad_DPad_Left, TEXT("DPadLeft"), false },
		{ EKeys::Gamepad_DPad_Right, TEXT("DPadRight"), false },
		{ EKeys::LeftMouseButton, TEXT("MouseLeft"), false },
		{ EKeys::RightMouseButton, TEXT("MouseRight"), false },
		{ EKeys::MiddleMouseButton, TEXT("MouseWheel"), false },
		{ EKeys::Mouse2D, TEXT("MouseMove"), false },
	};

	FString IconPath(const TCHAR* Name)
	{
		return FString::Printf(TEXT("%sT_UI_Input_%s.T_UI_Input_%s"), IconFolder, Name, Name);
	}

	FString PictureName(const FSlateBrush& Brush)
	{
		return GetPathNameSafe(Brush.GetResourceObject());
	}
}

// AC1: the sheet's 20 icons as 23 textures (the d-pad once per direction), each with transparent and opaque pixels in its alpha, set up as UI textures (no mips, UserInterface2D, UI group).
bool FBFInputIconTexturesTest::RunTest(const FString& Parameters)
{
	using namespace BFInputIconTestData;

	for (const TCHAR* Name : IconNames)
	{
		UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *IconPath(Name));
		if (!TestNotNull(FString::Printf(TEXT("T_UI_Input_%s loads"), Name), Texture))
		{
			continue;
		}
		TestEqual(FString::Printf(TEXT("T_UI_Input_%s: the source is 8-bit BGRA"), Name), static_cast<int32>(Texture->Source.GetFormat()), static_cast<int32>(TSF_BGRA8));
		TestFalse(FString::Printf(TEXT("T_UI_Input_%s keeps its alpha"), Name), Texture->CompressionNoAlpha);
		TestEqual(FString::Printf(TEXT("T_UI_Input_%s: UserInterface2D compression"), Name), static_cast<int32>(Texture->CompressionSettings.GetValue()), static_cast<int32>(TC_EditorIcon));
		TestEqual(FString::Printf(TEXT("T_UI_Input_%s: no mips"), Name), static_cast<int32>(Texture->MipGenSettings.GetValue()), static_cast<int32>(TMGS_NoMipmaps));
		TestEqual(FString::Printf(TEXT("T_UI_Input_%s: UI texture group"), Name), static_cast<int32>(Texture->LODGroup.GetValue()), static_cast<int32>(TEXTUREGROUP_UI));

		TArray64<uint8> Pixels;
		if (TestTrue(FString::Printf(TEXT("T_UI_Input_%s: the source pixels read"), Name), Texture->Source.GetMipData(Pixels, 0)))
		{
			int64 Clear = 0;
			int64 Solid = 0;
			for (int64 Alpha = 3; Alpha < Pixels.Num(); Alpha += 4)
			{
				Clear += Pixels[Alpha] == 0;
				Solid += Pixels[Alpha] == 255;
			}
			TestTrue(FString::Printf(TEXT("T_UI_Input_%s has transparent pixels around the icon (%lld)"), Name, Clear), Clear > 0);
			TestTrue(FString::Printf(TEXT("T_UI_Input_%s has opaque pixels (%lld)"), Name, Solid), Solid > 0);
		}
	}
	return true;
}

// AC2, AC3, AC4 in the data: every gamepad button and mouse key points at its new icon, the letters go on the blank bases only, the
// mouse keys are pictures, and keyboard keys stand on the new key cap drawn as a box.
bool FBFInputIconGlyphsTest::RunTest(const FString& Parameters)
{
	using namespace BFInputIconTestData;

	const UBFPauseMenuSettings* Settings = LoadObject<UBFPauseMenuSettings>(nullptr, SettingsPath);
	if (!TestNotNull(TEXT("DA_PauseMenu loads"), Settings))
	{
		return false;
	}
	for (const FExpectedIcon& Want : ExpectedIcons)
	{
		const FString KeyName = Want.Key.ToString();
		const FBFKeyGlyph* Glyph = Settings->KeyGlyphs.FindByPredicate([&Want](const FBFKeyGlyph& Each) { return Each.Key == Want.Key; });
		if (!TestNotNull(FString::Printf(TEXT("%s is in KeyGlyphs"), *KeyName), Glyph))
		{
			continue;
		}
		const FString Picture = PictureName(Glyph->Brush);
		TestEqual(FString::Printf(TEXT("%s is drawn on T_UI_Input_%s"), *KeyName, Want.Icon), Picture, IconPath(Want.Icon));
		TestEqual(FString::Printf(TEXT("%s keeps the icon's shape (drawn as an image)"), *KeyName), static_cast<int32>(Glyph->Brush.GetDrawType()), static_cast<int32>(ESlateBrushDrawType::Image));
		TestTrue(FString::Printf(TEXT("%s: the label is on the icon exactly when the icon is a blank base (%d)"), *KeyName, Want.bLabelOnIcon), Glyph->bShowLabel == Want.bLabelOnIcon);
		TestFalse(FString::Printf(TEXT("%s still has its label for the log and the tests"), *KeyName), Glyph->Label.IsEmpty());

		const FBFKeyGlyph Drawn = BFControlsGuideRules::GetGlyph(Want.Key, Settings->KeyGlyphs, Settings->KeyboardKeyBrush, Settings->GamepadKeyBrush);
		TestFalse(FString::Printf(TEXT("%s is a picture, not text"), *KeyName), Drawn.bTextOnly);
	}

	// The coordinator's note on AC2: the letters of LS and RS go under the press arrow, smaller and lower than on the other bases, so
	// they touch neither the arrow nor the inner ring.
	for (const FKey& Key : { EKeys::Gamepad_LeftThumbstick, EKeys::Gamepad_RightThumbstick })
	{
		const FBFKeyGlyph* Glyph = Settings->KeyGlyphs.FindByPredicate([&Key](const FBFKeyGlyph& Each) { return Each.Key == Key; });
		if (TestNotNull(FString::Printf(TEXT("%s is in KeyGlyphs"), *Key.ToString()), Glyph))
		{
			TestTrue(FString::Printf(TEXT("%s: the letters have their own smaller size (%d)"), *Key.ToString(), Glyph->LabelSize), Glyph->LabelSize > 0);
			TestTrue(FString::Printf(TEXT("%s: the letters sit under the press arrow (offset %.1f)"), *Key.ToString(), Glyph->LabelOffset.Y), Glyph->LabelOffset.Y > 0.f);
		}
	}

	const FString KeyCap = IconPath(TEXT("KeyCap"));
	TestEqual(TEXT("A keyboard key the table lacks stands on the new key cap"), PictureName(Settings->KeyboardKeyBrush), KeyCap);
	TestEqual(TEXT("The key cap stretches with its label (drawn as a box)"), static_cast<int32>(Settings->KeyboardKeyBrush.GetDrawType()), static_cast<int32>(ESlateBrushDrawType::Box));
	for (const FKey& Key : { EKeys::SpaceBar, EKeys::LeftAlt, EKeys::Escape, EKeys::W, EKeys::Q, EKeys::R })
	{
		const FBFKeyGlyph Drawn = BFControlsGuideRules::GetGlyph(Key, Settings->KeyGlyphs, Settings->KeyboardKeyBrush, Settings->GamepadKeyBrush);
		TestEqual(FString::Printf(TEXT("%s stands on the new key cap"), *Key.ToString()), PictureName(Drawn.Brush), KeyCap);
		TestEqual(FString::Printf(TEXT("%s: the key cap is drawn as a box"), *Key.ToString()), static_cast<int32>(Drawn.Brush.GetDrawType()), static_cast<int32>(ESlateBrushDrawType::Box));
		TestTrue(FString::Printf(TEXT("%s: the label is on the key cap"), *Key.ToString()), Drawn.bShowLabel && !Drawn.bTextOnly);
	}
	TestTrue(TEXT("A gamepad button the table lacks stands on one of the new icons"), PictureName(Settings->GamepadKeyBrush).StartsWith(IconFolder));
	return true;
}

#endif
