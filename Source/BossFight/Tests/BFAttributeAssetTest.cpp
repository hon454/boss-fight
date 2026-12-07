#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFBossAttributeSet.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "GameplayEffect.h"
#include "Tests/BFTestAttributeData.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFAttributeAssetTest, "BossFight.GASSkeleton.AttributeAssets",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFAttributeAssetTestData
{
	const TCHAR* PlayerCharacterClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	const TCHAR* PlayerInitEffectPath = TEXT("/Game/_BossFight/Player/Data/GE_Player_InitAttributes.GE_Player_InitAttributes_C");
	const TCHAR* DragonInitEffectPath = TEXT("/Game/_BossFight/Dragon/Data/GE_Dragon_InitAttributes.GE_Dragon_InitAttributes_C");
}

bool FBFAttributeAssetTest::RunTest(const FString& Parameters)
{
	using namespace BFAttributeAssetTestData;

	UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, PlayerCharacterClassPath);
	UClass* PlayerInitClass = LoadClass<UGameplayEffect>(nullptr, PlayerInitEffectPath);
	UClass* DragonInitClass = LoadClass<UGameplayEffect>(nullptr, DragonInitEffectPath);
	if (!TestNotNull(TEXT("Player blueprint loads"), PlayerClass) || !TestNotNull(TEXT("Player init effect loads"), PlayerInitClass) || !TestNotNull(TEXT("Dragon init effect loads"), DragonInitClass))
	{
		return false;
	}

	FBFTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ABFPlayerCharacter* Player = World.Get()->SpawnActor<ABFPlayerCharacter>(PlayerClass, FTransform::Identity, Params);
	if (!TestNotNull(TEXT("Player blueprint spawns"), Player))
	{
		return false;
	}

	const UAbilitySystemComponent* PlayerASC = Player->GetAbilitySystemComponent();
	const UGameplayEffect* PlayerInit = PlayerInitClass->GetDefaultObject<UGameplayEffect>();
	const float InitMaxHP = BFTestAttributeData::GetOverrideValue(*PlayerInit, UBFCombatAttributeSet::GetMaxHPAttribute());
	const float InitMaxStamina = BFTestAttributeData::GetOverrideValue(*PlayerInit, UBFPlayerAttributeSet::GetMaxStaminaAttribute());
	TestTrue(TEXT("Init asset sets MaxHP above zero"), InitMaxHP > 0.f);
	TestTrue(TEXT("Init asset sets MaxStamina above zero"), InitMaxStamina > 0.f);
	TestEqual(TEXT("MaxHP is the init asset value"), PlayerASC->GetNumericAttribute(UBFCombatAttributeSet::GetMaxHPAttribute()), InitMaxHP);
	TestEqual(TEXT("MaxStamina is the init asset value"), PlayerASC->GetNumericAttribute(UBFPlayerAttributeSet::GetMaxStaminaAttribute()), InitMaxStamina);
	TestEqual(TEXT("HP starts at MaxHP"), PlayerASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()), PlayerASC->GetNumericAttribute(UBFCombatAttributeSet::GetMaxHPAttribute()));
	TestEqual(TEXT("Stamina starts at MaxStamina"), PlayerASC->GetNumericAttribute(UBFPlayerAttributeSet::GetStaminaAttribute()), PlayerASC->GetNumericAttribute(UBFPlayerAttributeSet::GetMaxStaminaAttribute()));

	ABFBossCharacter* Boss = World.Spawn<ABFBossCharacter>();
	if (!TestNotNull(TEXT("Boss spawns"), Boss))
	{
		return false;
	}
	const UGameplayEffect* DragonInit = DragonInitClass->GetDefaultObject<UGameplayEffect>();
	const UGameplayEffect* Effects[] = { DragonInit };
	Boss->InitializeAttributes(Effects);

	const UAbilitySystemComponent* BossASC = Boss->GetAbilitySystemComponent();
	for (const FGameplayModifierInfo& Info : DragonInit->Modifiers)
	{
		float Expected = 0.f;
		if (TestTrue(FString::Printf(TEXT("%s has a static value in the asset"), *Info.Attribute.GetName()), Info.ModifierMagnitude.GetStaticMagnitudeIfPossible(1.f, Expected)))
		{
			TestEqual(FString::Printf(TEXT("Boss %s comes from the asset"), *Info.Attribute.GetName()), BossASC->GetNumericAttribute(Info.Attribute), Expected);
		}
	}
	TestEqual(TEXT("Boss HP starts at MaxHP"), BossASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()), BossASC->GetNumericAttribute(UBFCombatAttributeSet::GetMaxHPAttribute()));
	return true;
}

#endif
