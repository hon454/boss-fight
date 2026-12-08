#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFGameplayTags.h"
#include "Combat/BFAttackRules.h"
#include "Combat/BFHitFeelSettings.h"
#include "Combat/BFWeaponDefinition.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFAttackComboTest, "BossFight.Attack.Rules.Combo",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFWeaponFirstAttackTest, "BossFight.Attack.Rules.WeaponFirstAttack",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitStopSecondsTest, "BossFight.Attack.Rules.HitStopSeconds",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFAttackComboTest::RunTest(const FString& Parameters)
{
	UBFAttackDefinition* Light1 = NewObject<UBFAttackDefinition>();
	UBFAttackDefinition* Light2 = NewObject<UBFAttackDefinition>();
	UBFAttackDefinition* Light3 = NewObject<UBFAttackDefinition>();
	UBFAttackDefinition* Heavy1 = NewObject<UBFAttackDefinition>();
	UBFAttackDefinition* HeavyFollowUp = NewObject<UBFAttackDefinition>();
	Light1->NextLightAttack = Light2;
	Light2->NextLightAttack = Light3;
	Light2->NextHeavyAttack = HeavyFollowUp;

	using BFAttackRules::SelectNextAttack;

	TestEqual(TEXT("With no previous attack the first light attack starts"), SelectNextAttack(nullptr, EBFAttackInput::Light, Light1), static_cast<const UBFAttackDefinition*>(Light1));
	TestEqual(TEXT("Light after light 1 is light 2"), SelectNextAttack(Light1, EBFAttackInput::Light, Light1), static_cast<const UBFAttackDefinition*>(Light2));
	TestEqual(TEXT("Light after light 2 is light 3"), SelectNextAttack(Light2, EBFAttackInput::Light, Light1), static_cast<const UBFAttackDefinition*>(Light3));
	TestEqual(TEXT("Light after light 3 goes back to light 1"), SelectNextAttack(Light3, EBFAttackInput::Light, Light1), static_cast<const UBFAttackDefinition*>(Light1));

	TestEqual(TEXT("A filled heavy slot is followed"), SelectNextAttack(Light2, EBFAttackInput::Heavy, Heavy1), static_cast<const UBFAttackDefinition*>(HeavyFollowUp));
	TestEqual(TEXT("An empty heavy slot goes to the first heavy attack"), SelectNextAttack(Light1, EBFAttackInput::Heavy, Heavy1), static_cast<const UBFAttackDefinition*>(Heavy1));
	TestNull(TEXT("With no first attack for the input nothing starts"), SelectNextAttack(Light3, EBFAttackInput::Heavy, nullptr));
	return true;
}

bool FBFWeaponFirstAttackTest::RunTest(const FString& Parameters)
{
	UBFAttackDefinition* Light1 = NewObject<UBFAttackDefinition>();
	UBFWeaponDefinition* Weapon = NewObject<UBFWeaponDefinition>();
	Weapon->FirstAttacks.Add(BFGameplayTags::InputTag_Attack_Light, Light1);

	TestEqual(TEXT("The light input tag finds its first attack"), Weapon->FindFirstAttack(BFGameplayTags::InputTag_Attack_Light), static_cast<const UBFAttackDefinition*>(Light1));
	TestNull(TEXT("An input tag without a first attack finds nothing"), Weapon->FindFirstAttack(BFGameplayTags::InputTag_Dodge));
	TestNull(TEXT("An invalid tag finds nothing"), Weapon->FindFirstAttack(FGameplayTag()));
	return true;
}

bool FBFHitStopSecondsTest::RunTest(const FString& Parameters)
{
	UBFHitFeelSettings* Settings = NewObject<UBFHitFeelSettings>();
	Settings->HitStopSeconds.Add(EBFAttackWeight::Light, 0.05f);
	Settings->HitStopSeconds.Add(EBFAttackWeight::Medium, 0.08f);

	TestEqual(TEXT("Light weight reads its hit stop"), Settings->GetHitStopSeconds(EBFAttackWeight::Light), 0.05f);
	TestEqual(TEXT("Medium weight reads its hit stop"), Settings->GetHitStopSeconds(EBFAttackWeight::Medium), 0.08f);

	Settings->HitStopSeconds.Remove(EBFAttackWeight::Medium);
	TestEqual(TEXT("A weight without a value has no hit stop"), Settings->GetHitStopSeconds(EBFAttackWeight::Medium), 0.f);
	return true;
}

#endif
