#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Boss/BFBossCombatSettings.h"
#include "Character/BFTrainingDummy.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFDamageRules.h"
#include "Combat/BFWeaponDefinition.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "GameplayEffect.h"
#include "Tests/BFTestAttributeData.h"
#include "Tests/BFTestWorld.h"
#include "UI/BFBossHealthBarRules.h"
#include "UI/BFBossHealthBarSettings.h"
#include "UI/BFBossHealthBarViewModel.h"
#include "UI/BFResultBannerRules.h"
#include "UI/BFResultSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossHealthBarShowRuleTest, "BossFight.BossHealthBar.Rules.Show",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossHealthBarOpacityRuleTest, "BossFight.BossHealthBar.Rules.Opacity",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossHealthBarViewModelTest, "BossFight.BossHealthBar.ViewModel.FollowsBossHP",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossHealthBarViewModelPresenceTest, "BossFight.BossHealthBar.ViewModel.Presence",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossHealthBarVictoryTest, "BossFight.BossHealthBar.GoneBeforeVictoryBanner",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossHealthBarAssetTest, "BossFight.BossHealthBar.Assets",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFBossHealthBarTestData
{
	// The values the user chose on the mock-up (spec 2026-12-15-boss-health-bar-and-hud-tuning, preset A).
	const TCHAR* SettingsPath = TEXT("/Game/_BossFight/UI/DA_BossHealthBar.DA_BossHealthBar");
	const TCHAR* CombatSettingsPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Combat.DA_Dragon_Combat");
	constexpr float BarHeight = 35.f;
	constexpr float BarLength = 960.f;
	constexpr float HoldSeconds = 0.5f;
	constexpr float DrainPerSecond = 0.5f;
	constexpr float FadeSeconds = 0.5f;
	constexpr float Tolerance = 0.0001f;

	template <typename T>
	void SetFloat(T* Object, const TCHAR* Name, float Value)
	{
		*FindFProperty<FFloatProperty>(T::StaticClass(), Name)->template ContainerPtrToValuePtr<float>(Object) = Value;
	}

	const TCHAR* ResultSettingsPath = TEXT("/Game/_BossFight/UI/Result/DA_ResultScreen.DA_ResultScreen");
	const TCHAR* SwordPath = TEXT("/Game/_BossFight/Player/Data/DA_Player_Sword.DA_Player_Sword");
	const TCHAR* PlayerInitEffectPath = TEXT("/Game/_BossFight/Player/Data/GE_Player_InitAttributes.GE_Player_InitAttributes_C");
	const TCHAR* DragonInitEffectPath = TEXT("/Game/_BossFight/Dragon/Data/GE_Dragon_InitAttributes.GE_Dragon_InitAttributes_C");

	float GetDamage(const UBFAttackDefinition& Attack, const UGameplayEffect& Attacker, const UGameplayEffect& Target)
	{
		using BFTestAttributeData::GetOverrideValue;
		const float Negation = BFDamageRules::SelectNegation(Attack.DamageType, GetOverrideValue(Target, UBFCombatAttributeSet::GetDamageNegationPhysicalAttribute()),
			GetOverrideValue(Target, UBFCombatAttributeSet::GetDamageNegationFireAttribute()));
		return BFDamageRules::CalculateDamage(GetOverrideValue(Attacker, UBFCombatAttributeSet::GetAttackPowerAttribute()), Attack.AttackMultiplier, Negation);
	}

	// The largest damage of a combo that starts with Attack, over the light and heavy follow-ups. An attack counts once.
	float GetLargestComboDamage(const UBFAttackDefinition* Attack, const UGameplayEffect& Attacker, const UGameplayEffect& Target, TArray<const UBFAttackDefinition*> Before = {})
	{
		if (!Attack || Before.Contains(Attack))
		{
			return 0.f;
		}
		Before.Add(Attack);
		return GetDamage(*Attack, Attacker, Target)
			+ FMath::Max(GetLargestComboDamage(Attack->NextLightAttack, Attacker, Target, Before), GetLargestComboDamage(Attack->NextHeavyAttack, Attacker, Target, Before));
	}

	UBFBossHealthBarSettings* MakeSettings()
	{
		UBFBossHealthBarSettings* Settings = NewObject<UBFBossHealthBarSettings>();
		SetFloat(Settings, TEXT("BarHeight"), BarHeight);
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

bool FBFBossHealthBarShowRuleTest::RunTest(const FString& Parameters)
{
	using BFBossHealthBarRules::ShouldShow;

	TestFalse(TEXT("A dormant boss shows no bar"), ShouldShow(false, false, 1.f, 1.f));
	TestTrue(TEXT("An engaged boss shows the bar"), ShouldShow(true, false, 1.f, 1.f));
	TestTrue(TEXT("An engaged boss at 0 HP that is not dead yet shows the bar"), ShouldShow(true, false, 0.f, 0.f));
	TestTrue(TEXT("A dead boss keeps the bar while the delayed fill drains"), ShouldShow(true, true, 0.f, 0.3f));
	TestFalse(TEXT("A dead boss hides the bar once the delayed fill has drained"), ShouldShow(true, true, 0.f, 0.f));
	TestFalse(TEXT("A boss that is not engaged shows no bar even when dead"), ShouldShow(false, true, 0.f, 0.3f));
	TestFalse(TEXT("A delayed fill equal to the fill is not drawn"), BFBossHealthBarRules::IsDelayedFillVisible(0.5f, 0.5f));
	TestTrue(TEXT("A delayed fill longer than the fill is drawn"), BFBossHealthBarRules::IsDelayedFillVisible(0.5f, 0.6f));
	return true;
}

bool FBFBossHealthBarOpacityRuleTest::RunTest(const FString& Parameters)
{
	using namespace BFBossHealthBarTestData;
	using BFBossHealthBarRules::AdvanceOpacity;

	TestEqual(TEXT("Half the fade time shows half the opacity"), AdvanceOpacity(0.f, true, 0.25f, FadeSeconds), 0.5f, Tolerance);
	TestEqual(TEXT("The fade ends at 1"), AdvanceOpacity(0.9f, true, 0.25f, FadeSeconds), 1.f, Tolerance);
	TestEqual(TEXT("Hiding fades at the same rate"), AdvanceOpacity(1.f, false, 0.25f, FadeSeconds), 0.5f, Tolerance);
	TestEqual(TEXT("The fade out ends at 0"), AdvanceOpacity(0.1f, false, 0.25f, FadeSeconds), 0.f, Tolerance);
	TestEqual(TEXT("A 0 fade time shows at once"), AdvanceOpacity(0.f, true, 0.016f, 0.f), 1.f, Tolerance);
	TestEqual(TEXT("A 0 fade time hides at once"), AdvanceOpacity(1.f, false, 0.016f, 0.f), 0.f, Tolerance);
	TestEqual(TEXT("A hidden bar stays hidden"), AdvanceOpacity(0.f, false, 0.016f, FadeSeconds), 0.f, Tolerance);
	return true;
}

bool FBFBossHealthBarViewModelTest::RunTest(const FString& Parameters)
{
	using namespace BFBossHealthBarTestData;
	FFixture Fixture;
	if (!Fixture.Spawn(*this, 2000.f))
	{
		return false;
	}
	TestEqual(TEXT("A full boss fills the bar"), Fixture.ViewModel->GetFillPercent(), 1.f, Tolerance);
	TestEqual(TEXT("The bar height comes from the settings"), Fixture.ViewModel->GetBarHeight(), BarHeight, Tolerance);
	TestEqual(TEXT("The name comes from the binding"), Fixture.ViewModel->GetBossName().ToString(), FString(TEXT("Test Boss")));

	Fixture.SetHP(1500.f);
	TestEqual(TEXT("The fill follows HP / MaxHP"), Fixture.ViewModel->GetFillPercent(), 0.75f, Tolerance);
	TestEqual(TEXT("The delayed fill stays at first"), Fixture.ViewModel->GetDelayedFillPercent(), 1.f, Tolerance);
	Fixture.ViewModel->Tick(HoldSeconds);
	TestEqual(TEXT("The delayed fill stays for the hold"), Fixture.ViewModel->GetDelayedFillPercent(), 1.f, 0.001f);
	Fixture.ViewModel->Tick(0.2f);
	TestEqual(TEXT("After the hold it drains at the settings rate"), Fixture.ViewModel->GetDelayedFillPercent(), 1.f - DrainPerSecond * 0.2f, 0.001f);
	Fixture.ViewModel->Tick(1.f);
	TestEqual(TEXT("The delayed fill catches the fill"), Fixture.ViewModel->GetDelayedFillPercent(), 0.75f, Tolerance);
	return true;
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

// The shipped bar and banner values, after the player's strongest combo ends in the killing blow. Hits no further apart than the hold add up
// in the delayed fill, so the whole combo is the most it can hold. A full bar emptied at once (bf.Cheat.KillBoss) takes 3 s and is not covered.
bool FBFBossHealthBarVictoryTest::RunTest(const FString& Parameters)
{
	using namespace BFBossHealthBarTestData;
	const UBFBossHealthBarSettings* Settings = LoadObject<UBFBossHealthBarSettings>(nullptr, SettingsPath);
	const UBFResultSettings* Result = LoadObject<UBFResultSettings>(nullptr, ResultSettingsPath);
	const UBFWeaponDefinition* Sword = LoadObject<UBFWeaponDefinition>(nullptr, SwordPath);
	const UClass* PlayerInitClass = LoadClass<UGameplayEffect>(nullptr, PlayerInitEffectPath);
	const UClass* DragonInitClass = LoadClass<UGameplayEffect>(nullptr, DragonInitEffectPath);
	if (!TestNotNull(TEXT("DA_BossHealthBar loads"), Settings) || !TestNotNull(TEXT("DA_ResultScreen loads"), Result) || !TestNotNull(TEXT("DA_Player_Sword loads"), Sword)
		|| !TestNotNull(TEXT("Player init effect loads"), PlayerInitClass) || !TestNotNull(TEXT("Dragon init effect loads"), DragonInitClass))
	{
		return false;
	}
	const UGameplayEffect& PlayerInit = *PlayerInitClass->GetDefaultObject<UGameplayEffect>();
	const UGameplayEffect& DragonInit = *DragonInitClass->GetDefaultObject<UGameplayEffect>();
	float ComboDamage = 0.f;
	for (const TPair<FGameplayTag, TObjectPtr<const UBFAttackDefinition>>& FirstAttack : Sword->FirstAttacks)
	{
		ComboDamage = FMath::Max(ComboDamage, GetLargestComboDamage(FirstAttack.Value, PlayerInit, DragonInit));
	}
	const float DragonMaxHP = BFTestAttributeData::GetOverrideValue(DragonInit, UBFCombatAttributeSet::GetMaxHPAttribute());
	FFixture Fixture;
	if (!TestTrue(TEXT("The sword's combo damages the dragon"), ComboDamage > 0.f) || !TestTrue(TEXT("The dragon has more HP than one combo takes"), DragonMaxHP > ComboDamage)
		|| !Fixture.Spawn(*this, DragonMaxHP))
	{
		return false;
	}
	constexpr float StepSeconds = 1.f / 60.f;
	const float DelayedFillAtDeath = ComboDamage / DragonMaxHP;
	// Opacity from which the bar or the banner reads as clearly there.
	constexpr float ClearOpacity = 0.25f;
	Fixture.SetHP(ComboDamage);
	UBFBossHealthBarViewModel& ViewModel = *Fixture.ViewModel;
	ViewModel.BindBoss(Fixture.ASC, Settings, FText::GetEmpty());
	ViewModel.AdvancePresence(10.f, true, false);
	TestEqual(TEXT("The bar is there before the killing blow"), ViewModel.GetOpacity(), 1.f, Tolerance);

	const FBFResultBannerTiming Timing = Result->VictoryBanner.GetTiming();
	const float BannerFullSeconds = Timing.DelaySeconds + Timing.FadeInSeconds;
	Fixture.SetHP(0.f);
	TestEqual(TEXT("The killing blow leaves a delayed fill"), ViewModel.GetDelayedFillPercent(), DelayedFillAtDeath, Tolerance);
	float GoneSeconds = 0.f;
	float ClearTogetherSeconds = 0.f;
	constexpr float MaxSeconds = 10.f;
	while (ViewModel.IsVisible() && GoneSeconds < MaxSeconds)
	{
		ViewModel.Tick(StepSeconds);
		ViewModel.AdvancePresence(StepSeconds, true, true);
		GoneSeconds += StepSeconds;
		if (ViewModel.GetOpacity() >= ClearOpacity && BFResultBannerRules::GetOpacity(Timing, GoneSeconds) >= ClearOpacity)
		{
			ClearTogetherSeconds += StepSeconds;
		}
	}
	AddInfo(FString::Printf(TEXT("Combo damage %.1f of %.0f HP, delayed fill %.4f: the bar is gone after %.2f s, the victory banner is full after %.2f s"), ComboDamage, DragonMaxHP, DelayedFillAtDeath, GoneSeconds, BannerFullSeconds));
	TestTrue(FString::Printf(TEXT("The bar shows the drain first (%.2f s)"), GoneSeconds), GoneSeconds > Settings->DelayedHoldSeconds);
	TestTrue(FString::Printf(TEXT("The bar is gone (%.2f s) before the victory banner is full (%.2f s)"), GoneSeconds, BannerFullSeconds), GoneSeconds < BannerFullSeconds);
	TestEqual(TEXT("The bar and the banner are never clear together"), ClearTogetherSeconds, 0.f, Tolerance);
	return true;
}

bool FBFBossHealthBarAssetTest::RunTest(const FString& Parameters)
{
	using namespace BFBossHealthBarTestData;
	const UBFBossHealthBarSettings* Settings = LoadObject<UBFBossHealthBarSettings>(nullptr, SettingsPath);
	if (!TestNotNull(TEXT("DA_BossHealthBar loads"), Settings))
	{
		return false;
	}
	TestEqual(TEXT("Bar height"), Settings->BarHeight, BarHeight, Tolerance);
	TestEqual(TEXT("Delayed hold"), Settings->DelayedHoldSeconds, HoldSeconds, Tolerance);
	TestEqual(TEXT("Delayed drain per second"), Settings->DelayedDrainPerSecond, DrainPerSecond, Tolerance);
	TestEqual(TEXT("Fade in"), Settings->FadeInSeconds, FadeSeconds, Tolerance);

	const UBFBossCombatSettings* Combat = LoadObject<UBFBossCombatSettings>(nullptr, CombatSettingsPath);
	TestTrue(TEXT("The dragon has a display name"), Combat && !Combat->DisplayName.IsEmpty());

	const UWidgetBlueprintGeneratedClass* HUDClass = LoadObject<UWidgetBlueprintGeneratedClass>(nullptr, TEXT("/Game/_BossFight/UI/WBP_PlayerHUD.WBP_PlayerHUD_C"));
	const UWidgetTree* Tree = HUDClass ? HUDClass->GetWidgetTreeArchetype() : nullptr;
	if (!TestNotNull(TEXT("WBP_PlayerHUD has a widget tree"), Tree))
	{
		return false;
	}
	const USizeBox* Bar = Cast<USizeBox>(Tree->FindWidget(TEXT("SizeBox_BossBar")));
	if (TestNotNull(TEXT("The boss bar exists"), Bar))
	{
		TestEqual(TEXT("The boss bar is 960 wide"), Bar->GetWidthOverride(), BarLength, Tolerance);
	}
	TestNotNull(TEXT("The boss name exists"), Cast<UTextBlock>(Tree->FindWidget(TEXT("TextBlock_BossName"))));
	return true;
}

#endif
