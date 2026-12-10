#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Tests/BFTestAttributeData.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPlayerAttributesTest, "BossFight.GASSkeleton.PlayerAttributes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossAttributesTest, "BossFight.GASSkeleton.BossAttributes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFPlayerAttributesTest::RunTest(const FString& Parameters)
{
	using namespace BFTestAttributeData;

	FBFTestWorld World;
	ABFPlayerCharacter* Player = World.SpawnWithBlueprintMesh<ABFPlayerCharacter>();
	if (!TestNotNull(TEXT("Player spawned"), Player))
	{
		return false;
	}
	UAbilitySystemComponent* ASC = Player->GetAbilitySystemComponent();

	TestNotNull(TEXT("Player has the combat set"), ASC->GetSet<UBFCombatAttributeSet>());
	TestNotNull(TEXT("Player has the player set"), ASC->GetSet<UBFPlayerAttributeSet>());
	TestNull(TEXT("Player has no boss set"), ASC->GetSet<UBFBossAttributeSet>());

	const UGameplayEffect* InitEffect = MakePlayerInitEffect();
	const UGameplayEffect* Effects[] = { InitEffect };
	Player->InitializeAttributes(Effects);

	auto Value = [ASC](const FGameplayAttribute& Attribute) { return ASC->GetNumericAttribute(Attribute); };

	for (const FGameplayModifierInfo& Info : InitEffect->Modifiers)
	{
		TestEqual(FString::Printf(TEXT("%s comes from the init effect"), *Info.Attribute.GetName()), Value(Info.Attribute), GetOverrideValue(*InitEffect, Info.Attribute));
	}

	TestEqual(TEXT("HP starts at MaxHP"), Value(UBFCombatAttributeSet::GetHPAttribute()), Value(UBFCombatAttributeSet::GetMaxHPAttribute()));
	TestEqual(TEXT("Stamina starts at MaxStamina"), Value(UBFPlayerAttributeSet::GetStaminaAttribute()), Value(UBFPlayerAttributeSet::GetMaxStaminaAttribute()));

	const float HPBeforeRaise = Value(UBFCombatAttributeSet::GetHPAttribute());
	const float RaisedMaxHP = HPBeforeRaise * 2.f;
	ASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetMaxHPAttribute(), RaisedMaxHP);
	TestEqual(TEXT("Raising MaxHP leaves HP unchanged"), Value(UBFCombatAttributeSet::GetHPAttribute()), HPBeforeRaise);

	const float LoweredMax = 10.f;
	ASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetMaxHPAttribute(), LoweredMax);
	ASC->SetNumericAttributeBase(UBFPlayerAttributeSet::GetMaxStaminaAttribute(), LoweredMax);
	TestEqual(TEXT("HP is pulled down to a lowered MaxHP"), Value(UBFCombatAttributeSet::GetHPAttribute()), LoweredMax);
	TestEqual(TEXT("Stamina is pulled down to a lowered MaxStamina"), Value(UBFPlayerAttributeSet::GetStaminaAttribute()), LoweredMax);

	const float MaxHP = Value(UBFCombatAttributeSet::GetMaxHPAttribute());
	const float MaxStamina = Value(UBFPlayerAttributeSet::GetMaxStaminaAttribute());
	ASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), MaxHP * 2.f);
	ASC->SetNumericAttributeBase(UBFPlayerAttributeSet::GetStaminaAttribute(), MaxStamina * 2.f);
	TestEqual(TEXT("HP stays at or below MaxHP"), Value(UBFCombatAttributeSet::GetHPAttribute()), MaxHP);
	TestEqual(TEXT("Stamina stays at or below MaxStamina"), Value(UBFPlayerAttributeSet::GetStaminaAttribute()), MaxStamina);

	ASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), -MaxHP);
	ASC->SetNumericAttributeBase(UBFPlayerAttributeSet::GetStaminaAttribute(), -MaxStamina);
	TestEqual(TEXT("HP stays at or above zero"), Value(UBFCombatAttributeSet::GetHPAttribute()), 0.f);
	TestEqual(TEXT("Stamina stays at or above zero"), Value(UBFPlayerAttributeSet::GetStaminaAttribute()), 0.f);

	return true;
}

bool FBFBossAttributesTest::RunTest(const FString& Parameters)
{
	using namespace BFTestAttributeData;

	FBFTestWorld World;
	ABFBossCharacter* Boss = World.Spawn<ABFBossCharacter>();
	if (!TestNotNull(TEXT("Boss spawned"), Boss))
	{
		return false;
	}
	UAbilitySystemComponent* ASC = Boss->GetAbilitySystemComponent();

	TestNotNull(TEXT("Boss has the combat set"), ASC->GetSet<UBFCombatAttributeSet>());
	TestNotNull(TEXT("Boss has the boss set"), ASC->GetSet<UBFBossAttributeSet>());
	TestNull(TEXT("Boss has no player set"), ASC->GetSet<UBFPlayerAttributeSet>());

	const UGameplayEffect* InitEffect = MakeBossInitEffect();
	const UGameplayEffect* Effects[] = { InitEffect };
	Boss->InitializeAttributes(Effects);

	for (const FGameplayModifierInfo& Info : InitEffect->Modifiers)
	{
		TestEqual(FString::Printf(TEXT("%s comes from the init effect"), *Info.Attribute.GetName()),
			ASC->GetNumericAttribute(Info.Attribute), GetOverrideValue(*InitEffect, Info.Attribute));
	}
	TestEqual(TEXT("Boss HP starts at MaxHP"), ASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()), ASC->GetNumericAttribute(UBFCombatAttributeSet::GetMaxHPAttribute()));
	TestEqual(TEXT("Boss has no active effect deriving attributes"), ASC->GetActiveEffects(FGameplayEffectQuery()).Num(), 0);

	return true;
}

#endif
