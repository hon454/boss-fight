#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "GameplayEffect.h"
#include "Character/BFTrainingDummy.h"
#include "Tests/BFTestWorld.h"
#include "UI/BFHealthBarRules.h"
#include "UI/BFHealthBarSettings.h"
#include "UI/BFHealthBarViewModel.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHealthBarDelayedRuleTest, "BossFight.HealthBar.Rules.DelayedFill",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHealthBarViewModelRiseTest, "BossFight.HealthBar.ViewModel.RiseSmoothing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHealthBarViewModelTest, "BossFight.HealthBar.ViewModel.FollowsAttributes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHealthBarViewModelContinuousDrainTest, "BossFight.HealthBar.ViewModel.ContinuousDrain",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFHealthBarTestData
{
	constexpr float LengthPerPoint = 0.745f;
	constexpr float BarHeight = 20.f;
	constexpr float MaxBarLength = 960.f;
	constexpr float HoldSeconds = 0.5f;
	constexpr float DrainPerSecond = 0.5f;
	constexpr float Tolerance = 0.0001f;

	UBFHealthBarSettings* MakeSettings()
	{
		UBFHealthBarSettings* Settings = NewObject<UBFHealthBarSettings>();
		*FindFProperty<FFloatProperty>(UBFHealthBarSettings::StaticClass(), TEXT("LengthPerPoint"))->ContainerPtrToValuePtr<float>(Settings) = LengthPerPoint;
		*FindFProperty<FFloatProperty>(UBFHealthBarSettings::StaticClass(), TEXT("BarHeight"))->ContainerPtrToValuePtr<float>(Settings) = BarHeight;
		*FindFProperty<FFloatProperty>(UBFHealthBarSettings::StaticClass(), TEXT("MaxBarLength"))->ContainerPtrToValuePtr<float>(Settings) = MaxBarLength;
		*FindFProperty<FFloatProperty>(UBFHealthBarSettings::StaticClass(), TEXT("DelayedHoldSeconds"))->ContainerPtrToValuePtr<float>(Settings) = HoldSeconds;
		*FindFProperty<FFloatProperty>(UBFHealthBarSettings::StaticClass(), TEXT("DelayedDrainPerSecond"))->ContainerPtrToValuePtr<float>(Settings) = DrainPerSecond;
		return Settings;
	}

	struct FFixture
	{
		FBFTestWorld World;
		ABFTrainingDummy* Owner = nullptr;
		UBFAbilitySystemComponent* ASC = nullptr;
		UBFHealthBarViewModel* ViewModel = nullptr;

		bool Spawn(FAutomationTestBase& Test, float MaxHP)
		{
			Owner = World.Spawn<ABFTrainingDummy>();
			if (!Test.TestNotNull(TEXT("Owner spawns"), Owner))
			{
				return false;
			}
			ASC = Owner->GetBFAbilitySystemComponent();
			SetMaxHP(MaxHP);
			SetHP(MaxHP);
			ViewModel = NewObject<UBFHealthBarViewModel>();
			ViewModel->Bind(ASC, UBFCombatAttributeSet::GetHPAttribute(), UBFCombatAttributeSet::GetMaxHPAttribute(), MakeSettings());
			return true;
		}

		void SetHP(float Value) const { ASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), Value); }
		void SetMaxHP(float Value) const { ASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetMaxHPAttribute(), Value); }
	};
}

bool FBFHealthBarDelayedRuleTest::RunTest(const FString& Parameters)
{
	using namespace BFHealthBarTestData;
	using BFHealthBarRules::Advance;
	using BFHealthBarRules::OnFillChanged;

	FBFDelayedFill Delayed{1.f, 0.f};
	Delayed = OnFillChanged(Delayed, 1.f, 0.7f, HoldSeconds);
	TestEqual(TEXT("A hit leaves the delayed fill where it was"), Delayed.Percent, 1.f, Tolerance);
	TestEqual(TEXT("A hit starts the hold"), Delayed.HoldSecondsLeft, HoldSeconds, Tolerance);

	Delayed = Advance(Delayed, 0.7f, 0.4f, DrainPerSecond);
	TestEqual(TEXT("The delayed fill stays during the hold"), Delayed.Percent, 1.f, Tolerance);
	Delayed = Advance(Delayed, 0.7f, 0.2f, DrainPerSecond);
	TestEqual(TEXT("After the hold the delayed fill drains for the rest of the frame"), Delayed.Percent, 0.95f, Tolerance);
	Delayed = Advance(Delayed, 0.7f, 0.2f, DrainPerSecond);
	TestEqual(TEXT("It drains at the fixed rate"), Delayed.Percent, 0.85f, Tolerance);
	Delayed = Advance(Delayed, 0.7f, 1.f, DrainPerSecond);
	TestEqual(TEXT("It stops at the front fill"), Delayed.Percent, 0.7f, Tolerance);

	FBFDelayedFill Rehit{1.f, 0.f};
	Rehit = OnFillChanged(Rehit, 1.f, 0.8f, HoldSeconds);
	Rehit = Advance(Rehit, 0.8f, 0.3f, DrainPerSecond);
	Rehit = OnFillChanged(Rehit, 0.8f, 0.6f, HoldSeconds);
	TestEqual(TEXT("A hit during the hold restarts the hold"), Rehit.HoldSecondsLeft, HoldSeconds, Tolerance);
	Rehit = Advance(Rehit, 0.6f, 0.45f, DrainPerSecond);
	TestEqual(TEXT("The restarted hold keeps the delayed fill"), Rehit.Percent, 1.f, Tolerance);

	FBFDelayedFill Heal{0.9f, 0.3f};
	Heal = OnFillChanged(Heal, 0.5f, 0.95f, HoldSeconds);
	TestEqual(TEXT("A heal past the delayed fill snaps it to the front fill"), Heal.Percent, 0.95f, Tolerance);
	TestEqual(TEXT("A heal past the delayed fill ends the hold"), Heal.HoldSecondsLeft, 0.f, Tolerance);

	FBFDelayedFill SmallHeal{0.9f, 0.3f};
	SmallHeal = OnFillChanged(SmallHeal, 0.5f, 0.6f, HoldSeconds);
	TestEqual(TEXT("A heal below the delayed fill keeps it"), SmallHeal.Percent, 0.9f, Tolerance);
	return true;
}

bool FBFHealthBarViewModelContinuousDrainTest::RunTest(const FString& Parameters)
{
	using namespace BFHealthBarTestData;
	FFixture Fixture;
	if (!Fixture.Spawn(*this, 1000.f))
	{
		return false;
	}
	UGameplayEffect* Drain = NewObject<UGameplayEffect>(GetTransientPackage(), TEXT("TestContinuousDrain"));
	Drain->DurationPolicy = EGameplayEffectDurationType::Instant;
	FGameplayModifierInfo Modifier;
	Modifier.Attribute = UBFCombatAttributeSet::GetHPAttribute();
	Modifier.ModifierOp = EGameplayModOp::Additive;
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(-10.f));
	Drain->Modifiers.Add(Modifier);
	auto ApplyDrain = [&](bool bContinuous)
	{
		FGameplayEffectSpec Spec(Drain, Fixture.ASC->MakeEffectContext(), 1.f);
		if (bContinuous)
		{
			Spec.AddDynamicAssetTag(BFGameplayTags::Effect_ContinuousDrain);
		}
		Fixture.ASC->ApplyGameplayEffectSpecToSelf(Spec);
	};

	constexpr float Frame = 0.1f;
	for (int32 Step = 0; Step < 5; ++Step)
	{
		ApplyDrain(true);
		Fixture.ViewModel->Tick(Frame);
		TestEqual(TEXT("A tagged drain leaves no yellow part"), Fixture.ViewModel->GetDelayedFillPercent(), Fixture.ViewModel->GetFillPercent(), Tolerance);
	}

	ApplyDrain(false);
	const float YellowTop = Fixture.ViewModel->GetDelayedFillPercent();
	TestTrue(TEXT("An untagged spend makes a yellow part"), YellowTop > Fixture.ViewModel->GetFillPercent() + 0.005f);

	float Elapsed = 0.f;
	bool bMet = false;
	for (int32 Step = 0; Step < 100 && !bMet; ++Step)
	{
		ApplyDrain(true);
		Fixture.ViewModel->Tick(Frame);
		Elapsed += Frame;
		if (Elapsed <= HoldSeconds - Tolerance)
		{
			TestEqual(TEXT("The hold is not stretched by a continuous drain"), Fixture.ViewModel->GetDelayedFillPercent(), YellowTop, Tolerance);
		}
		TestTrue(TEXT("The yellow part never goes below the front fill"), Fixture.ViewModel->GetDelayedFillPercent() >= Fixture.ViewModel->GetFillPercent() - Tolerance);
		bMet = FMath::IsNearlyEqual(Fixture.ViewModel->GetDelayedFillPercent(), Fixture.ViewModel->GetFillPercent(), Tolerance);
	}
	TestTrue(TEXT("The yellow part meets the falling front fill"), bMet);
	TestTrue(TEXT("It meets it after the hold"), Elapsed > HoldSeconds);
	return true;
}

bool FBFHealthBarViewModelTest::RunTest(const FString& Parameters)
{
	using namespace BFHealthBarTestData;
	FFixture Fixture;
	if (!Fixture.Spawn(*this, 600.f))
	{
		return false;
	}
	TestEqual(TEXT("Full HP fills the bar"), Fixture.ViewModel->GetFillPercent(), 1.f, Tolerance);
	Fixture.SetHP(300.f);
	TestEqual(TEXT("The fill follows HP / MaxHP at 50%"), Fixture.ViewModel->GetFillPercent(), 0.5f, Tolerance);
	Fixture.SetHP(150.f);
	TestEqual(TEXT("The fill follows HP / MaxHP at 25%"), Fixture.ViewModel->GetFillPercent(), 0.25f, Tolerance);
	Fixture.SetMaxHP(300.f);
	TestEqual(TEXT("The fill follows a MaxHP change"), Fixture.ViewModel->GetFillPercent(), 0.5f, Tolerance);
	Fixture.SetHP(0.f);
	TestEqual(TEXT("0 HP empties the bar"), Fixture.ViewModel->GetFillPercent(), 0.f, Tolerance);
	TestEqual(TEXT("The height comes from the settings"), Fixture.ViewModel->GetBarHeight(), BarHeight, Tolerance);
	TestEqual(TEXT("A 0 maximum leaves the bar empty"), BFHealthBarRules::GetFillPercent(10.f, 0.f), 0.f);
	TestEqual(TEXT("The fill never goes above 1"), BFHealthBarRules::GetFillPercent(800.f, 671.f), 1.f);

	for (const float MaxHP : { 600.f, 1000.f })
	{
		Fixture.SetMaxHP(MaxHP);
		TestEqual(FString::Printf(TEXT("The bar's length at a MaxHP of %.0f"), MaxHP), Fixture.ViewModel->GetBarLength(), MaxHP * LengthPerPoint, 0.01f);
	}
	Fixture.SetMaxHP(2000.f);
	TestEqual(TEXT("The bar's length stops at the cap"), Fixture.ViewModel->GetBarLength(), MaxBarLength, 0.01f);
	return true;
}

bool FBFHealthBarViewModelRiseTest::RunTest(const FString& Parameters)
{
	using namespace BFHealthBarTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this, 1000.f))
	{
		return false;
	}
	UBFHealthBarSettings* Settings = MakeSettings();
	*FindFProperty<FFloatProperty>(UBFHealthBarSettings::StaticClass(), TEXT("FillRiseSmoothingSeconds"))->ContainerPtrToValuePtr<float>(Settings) = 0.15f;
	Fixture.SetHP(200.f);
	Fixture.ViewModel->Bind(Fixture.ASC, UBFCombatAttributeSet::GetHPAttribute(), UBFCombatAttributeSet::GetMaxHPAttribute(), Settings);
	TestEqual(TEXT("Binding starts at the attribute"), Fixture.ViewModel->GetFillPercent(), 0.2f, Tolerance);

	Fixture.SetHP(600.f);
	TestEqual(TEXT("A rise does not jump the bar"), Fixture.ViewModel->GetFillPercent(), 0.2f, Tolerance);
	Fixture.ViewModel->Tick(0.016f);
	const float AfterFrame = Fixture.ViewModel->GetFillPercent();
	TestTrue(TEXT("A frame moves the bar toward the attribute"), AfterFrame > 0.2f && AfterFrame < 0.6f);
	TestEqual(TEXT("The delayed fill follows the rising bar"), Fixture.ViewModel->GetDelayedFillPercent(), AfterFrame, Tolerance);
	for (int32 Frame = 0; Frame < 200; ++Frame)
	{
		Fixture.ViewModel->Tick(0.016f);
	}
	TestEqual(TEXT("The bar settles on the attribute"), Fixture.ViewModel->GetFillPercent(), 0.6f, Tolerance);

	Fixture.SetHP(100.f);
	TestEqual(TEXT("A drop is immediate"), Fixture.ViewModel->GetFillPercent(), 0.1f, Tolerance);

	using BFHealthBarRules::AdvanceDisplayedFill;
	TestEqual(TEXT("Splitting a step in two lands on the same value"), AdvanceDisplayedFill(AdvanceDisplayedFill(0.f, 1.f, 0.05f, 0.15f), 1.f, 0.05f, 0.15f),
		AdvanceDisplayedFill(0.f, 1.f, 0.1f, 0.15f), Tolerance);
	TestEqual(TEXT("A huge delta never overshoots"), AdvanceDisplayedFill(0.2f, 0.8f, 100.f, 0.15f), 0.8f, Tolerance);
	return true;
}

#endif
