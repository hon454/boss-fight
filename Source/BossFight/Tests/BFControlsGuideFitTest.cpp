#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "BossFight.h"
#include "Blueprint/UserWidget.h"
#include "Components/SizeBox.h"
#include "Engine/Engine.h"
#include "Framework/Application/SlateApplication.h"
#include "InputMappingContext.h"
#include "UI/BFControlsGuideRowWidget.h"
#include "UI/BFControlsGuideRules.h"
#include "UI/BFPauseMenuSettings.h"

// Spec Q-020 AC1: the keys of a row fit their column. The real widgets are laid out by Slate at the 1920 x 1080 design scale.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFControlsGuideColumnFitTest, "BossFight.UI.Pause.ControlsGuide.Fit.Columns",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFControlsGuideFitTestData
{
	const TCHAR* SettingsPath = TEXT("/Game/_BossFight/UI/Pause/DA_PauseMenu.DA_PauseMenu");
	const TCHAR* MappingContextPath = TEXT("/Game/_BossFight/Input/IMC_Player.IMC_Player");
	const TCHAR* RowClassPath = TEXT("/Game/_BossFight/UI/Pause/WBP_ControlsGuideRow.WBP_ControlsGuideRow_C");

	// The keyboard and mouse keys stay this far from the gamepad column.
	constexpr float ColumnGap = 24.f;

	UWorld* FindEditorWorld()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::Editor && Context.World())
			{
				return Context.World();
			}
		}
		return nullptr;
	}
}

bool FBFControlsGuideColumnFitTest::RunTest(const FString& Parameters)
{
	using namespace BFControlsGuideFitTestData;

	const UBFPauseMenuSettings* Settings = LoadObject<UBFPauseMenuSettings>(nullptr, SettingsPath);
	const UInputMappingContext* Context = LoadObject<UInputMappingContext>(nullptr, MappingContextPath);
	const UClass* RowClass = LoadObject<UClass>(nullptr, RowClassPath);
	UWorld* World = FindEditorWorld();
	if (!TestNotNull(TEXT("DA_PauseMenu loads"), Settings) || !TestNotNull(TEXT("IMC_Player loads"), Context) || !TestNotNull(TEXT("WBP_ControlsGuideRow loads"), RowClass)
		|| !TestNotNull(TEXT("The editor world"), World) || !TestTrue(TEXT("Slate runs"), FSlateApplication::IsInitialized()))
	{
		return false;
	}

	const TArray<FBFControlsGuideRowView> Views = BFControlsGuideRules::BuildRowViews(Context->GetMappings(), Settings->KeyGlyphs, Settings->KeyboardKeyBrush,
		Settings->GamepadKeyBrush);
	TestTrue(TEXT("IMC_Player gives the guide rows"), Views.Num() > 0);
	for (const FBFControlsGuideRowView& View : Views)
	{
		UBFControlsGuideRowWidget* Row = CreateWidget<UBFControlsGuideRowWidget>(World, const_cast<UClass*>(RowClass));
		if (!TestNotNull(TEXT("The row widget"), Row))
		{
			continue;
		}
		Row->SetRow(View);
		// Held until the row is measured: the user widget keeps only a weak pointer to its Slate widget.
		const TSharedRef<SWidget> RowRoot = Row->TakeWidget();
		RowRoot->SlatePrepass(1.f);
		const FString Name = View.ActionName.ToString();
		const TPair<const TCHAR*, const TCHAR*> Columns[] = { { TEXT("KeyboardKeys"), TEXT("SizeBox_Keyboard") }, { TEXT("GamepadKeys"), TEXT("SizeBox_Gamepad") } };
		for (const TPair<const TCHAR*, const TCHAR*>& Column : Columns)
		{
			const UWidget* Keys = Row->GetWidgetFromName(Column.Key);
			const USizeBox* Box = Cast<USizeBox>(Row->GetWidgetFromName(Column.Value));
			if (!TestNotNull(FString::Printf(TEXT("%s: %s"), *Name, Column.Key), Keys) || !TestNotNull(FString::Printf(TEXT("%s: %s"), *Name, Column.Value), Box))
			{
				continue;
			}
			const float Width = Keys->GetDesiredSize().X;
			const bool bHasKeys = FCString::Strcmp(Column.Key, TEXT("KeyboardKeys")) == 0 ? View.KeyboardKeys.Num() > 0 : View.GamepadKeys.Num() > 0;
			UE_LOG(LogBossFight, Log, TEXT("BFControlsGuideFit row '%s' %s width=%.1f column=%.1f"), *Name, Column.Key, Width, Box->GetWidthOverride());
			if (bHasKeys)
			{
				TestTrue(FString::Printf(TEXT("%s: the %s are measured (%.1f)"), *Name, Column.Key, Width), Width > 0.f);
			}
			TestTrue(FString::Printf(TEXT("%s: the %s (%.1f) stay %.0f inside their column (%.1f)"), *Name, Column.Key, Width, ColumnGap, Box->GetWidthOverride()),
				Width + ColumnGap <= Box->GetWidthOverride());
		}
	}
	return true;
}

#endif
