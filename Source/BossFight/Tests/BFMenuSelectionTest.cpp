#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "CommonButtonBase.h"
#include "CommonInputTypeEnum.h"
#include "CommonTextBlock.h"
#include "Engine/UserInterfaceSettings.h"
#include "UI/BFMenuSelectionRules.h"

// Spec Q-022 AC2: only the selected button is highlighted. A button under the mouse draws what it draws without the mouse, selected or not,
// and the engine draws no outline of its own around the focus.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMenuButtonStyleTest, "BossFight.UI.Menu.ButtonStyles",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMenuFocusOutlineTest, "BossFight.UI.Menu.NoFocusOutline",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
// Spec Q-022 AC1: only a move of the player's mouse selects the button under it.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMenuMouseMoveTest, "BossFight.UI.Menu.MouseMove",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFMenuSelectionTestData
{
	const TCHAR* StylePaths[] = {
		TEXT("/Game/_BossFight/UI/Title/BP_TitleButtonStyle.BP_TitleButtonStyle_C"),
		TEXT("/Game/_BossFight/UI/Pause/BP_PauseButtonStyle.BP_PauseButtonStyle_C"),
		TEXT("/Game/_BossFight/UI/Pause/BP_PauseBackButtonStyle.BP_PauseBackButtonStyle_C"),
		TEXT("/Game/_BossFight/UI/Result/BP_ResultButtonStyle.BP_ResultButtonStyle_C") };

	// CommonUI keeps the button's text style when the hovered one is empty.
	bool KeepsTextStyle(const UCommonTextStyle* Hovered, const UCommonTextStyle* Base)
	{
		return !Hovered || Hovered == Base;
	}
}

bool FBFMenuButtonStyleTest::RunTest(const FString& Parameters)
{
	using namespace BFMenuSelectionTestData;
	for (const TCHAR* Path : StylePaths)
	{
		const UClass* StyleClass = LoadObject<UClass>(nullptr, Path);
		const UCommonButtonStyle* Style = StyleClass ? Cast<UCommonButtonStyle>(StyleClass->GetDefaultObject()) : nullptr;
		if (!TestNotNull(FString::Printf(TEXT("%s loads"), Path), Style))
		{
			continue;
		}
		const FString Name = StyleClass->GetName();
		TestTrue(Name + TEXT(": the hovered brush is the normal one"), Style->NormalHovered == Style->NormalBase);
		TestTrue(Name + TEXT(": the selected button's hovered brush is the selected one"), Style->SelectedHovered == Style->SelectedBase);
		TestFalse(Name + TEXT(": the selected brush differs from the normal one"), Style->SelectedBase == Style->NormalBase);
		TestTrue(Name + TEXT(": the hovered text is the normal text"), KeepsTextStyle(Style->GetNormalHoveredTextStyle(), Style->GetNormalTextStyle()));
		TestTrue(Name + TEXT(": the selected button's hovered text is the selected text"), KeepsTextStyle(Style->GetSelectedHoveredTextStyle(), Style->GetSelectedTextStyle()));
	}
	return true;
}

bool FBFMenuFocusOutlineTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("The focus outline rule"), static_cast<int32>(GetDefault<UUserInterfaceSettings>()->RenderFocusRule), static_cast<int32>(ERenderFocusRule::Never));
	return true;
}

bool FBFMenuMouseMoveTest::RunTest(const FString& Parameters)
{
	using namespace BFMenuSelectionRules;
	const FVector2D Here(100.0, 200.0);
	const FVector2D There(101.0, 200.0);
	TestTrue(TEXT("The mouse moves by a pixel"), IsMouseMove(Here, There, ECommonInputType::MouseAndKeyboard));
	TestFalse(TEXT("The cursor rests"), IsMouseMove(Here, Here, ECommonInputType::MouseAndKeyboard));
	TestFalse(TEXT("The first event after the engine may have moved the cursor"), IsMouseMove(TOptional<FVector2D>(), There, ECommonInputType::MouseAndKeyboard));
	TestFalse(TEXT("The pad moves the cursor to the focused button"), IsMouseMove(Here, There, ECommonInputType::Gamepad));
	return true;
}

#endif
