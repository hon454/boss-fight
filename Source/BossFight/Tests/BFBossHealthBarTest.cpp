#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "Character/BFTrainingDummy.h"
#include "Tests/BFTestWorld.h"
#include "UI/BFBossHealthBarSettings.h"
#include "UI/BFBossHealthBarViewModel.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossHealthBarViewModelPresenceTest, "BossFight.BossHealthBar.ViewModel.Presence",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFBossHealthBarTestData
{
	constexpr float HoldSeconds = 0.5f;
	constexpr float DrainPerSecond = 0.5f;
	constexpr float FadeSeconds = 0.5f;
	constexpr float Tolerance = 0.0001f;

	template <typename T>
	void SetFloat(T* Object, const TCHAR* Name, float Value)
	{
		*FindFProperty<FFloatProperty>(T::StaticClass(), Name)->template ContainerPtrToValuePtr<float>(Object) = Value;
	}

	UBFBossHealthBarSettings* MakeSettings()
	{
		UBFBossHealthBarSettings* Settings = NewObject<UBFBossHealthBarSettings>();
		SetFloat(Settings, TEXT("DelayedHoldSeconds"), HoldSeconds);
		SetFloat(Settings, TEXT("DelayedDrainPerSecond"), DrainPerSecond);
		SetFloat(Settings, TEXT("FadeInSeconds"), FadeSeconds);
		return Settings;
	}

	struct FFixture
	{
		FBFTestWorld World;
		ABFTrainingDummy* Owner = nullptr;
		UBFAbilitySystemComponent* ASC = nullptr;
		UBFBossHealthBarViewModel* ViewModel = nullptr;

		bool Spawn(FAutomationTestBase& Test, float MaxHP)
		{
			Owner = World.Spawn<ABFTrainingDummy>();
			if (!Test.TestNotNull(TEXT("Owner spawns"), Owner))
			{
				return false;
			}
			ASC = Owner->GetBFAbilitySystemComponent();
			ASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetMaxHPAttribute(), MaxHP);
			SetHP(MaxHP);
			ViewModel = NewObject<UBFBossHealthBarViewModel>();
			ViewModel->BindBoss(ASC, MakeSettings(), FText::FromString(TEXT("Test Boss")));
			return true;
		}

		void SetHP(float Value) const { ASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), Value); }
	};
}

bool FBFBossHealthBarViewModelPresenceTest::RunTest(const FString& Parameters)
{
	using namespace BFBossHealthBarTestData;
	FFixture Fixture;
	if (!Fixture.Spawn(*this, 2000.f))
	{
		return false;
	}
	UBFBossHealthBarViewModel& ViewModel = *Fixture.ViewModel;
	const auto Step = [&ViewModel](float Seconds, bool bEngaged, bool bDead)
	{
		ViewModel.Tick(Seconds);
		ViewModel.AdvancePresence(Seconds, bEngaged, bDead);
	};

	Step(1.f, false, false);
	TestFalse(TEXT("The bar is hidden while the boss is dormant"), ViewModel.IsVisible());
	TestEqual(TEXT("A hidden bar has no opacity"), ViewModel.GetOpacity(), 0.f, Tolerance);

	Step(FadeSeconds * 0.5f, true, false);
	TestTrue(TEXT("The bar shows when the boss is engaged"), ViewModel.IsVisible());
	TestEqual(TEXT("It is half way in after half the fade time"), ViewModel.GetOpacity(), 0.5f, Tolerance);
	TestFalse(TEXT("A full bar that fades in does not draw the delayed fill"), ViewModel.IsDelayedFillVisible());
	Step(FadeSeconds, true, false);
	TestEqual(TEXT("It is fully in after the fade time"), ViewModel.GetOpacity(), 1.f, Tolerance);

	Fixture.SetHP(0.f);
	Step(0.1f, true, true);
	TestTrue(TEXT("A dead boss keeps the bar while the delayed fill is there"), ViewModel.IsVisible());
	TestTrue(TEXT("The delayed fill is drawn while it is longer than the fill"), ViewModel.IsDelayedFillVisible());
	TestEqual(TEXT("The bar stays opaque while the delayed fill drains"), ViewModel.GetOpacity(), 1.f, Tolerance);
	Step(HoldSeconds + 1.f / DrainPerSecond, true, true);
	TestFalse(TEXT("A drained delayed fill is not drawn while the bar fades out"), ViewModel.IsDelayedFillVisible());
	Step(FadeSeconds, true, true);
	TestFalse(TEXT("The bar is gone after the delayed fill has drained and the fade ended"), ViewModel.IsVisible());

	ViewModel.BindBoss(nullptr, nullptr, FText::GetEmpty());
	TestFalse(TEXT("No boss shows no bar"), ViewModel.IsVisible());
	return true;
}

#endif
