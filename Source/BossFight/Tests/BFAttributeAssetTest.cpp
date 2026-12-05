#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFBossAttributeSet.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Engine/CurveTable.h"
#include "GameplayEffect.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFAttributeAssetTest, "BossFight.GASSkeleton.AttributeAssets",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFAttributeAssetTestData
{
	const TCHAR* PlayerCharacterClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	const TCHAR* PlayerScalingCurvesPath = TEXT("/Game/_BossFight/Player/Data/CT_Player_AttributeScaling.CT_Player_AttributeScaling");
	const TCHAR* DragonInitEffectPath = TEXT("/Game/_BossFight/Dragon/Data/GE_Dragon_InitAttributes.GE_Dragon_InitAttributes_C");
	const FName AssetVigorToMaxHPRow(TEXT("Vigor.MaxHP"));
	const FName AssetEnduranceToMaxStaminaRow(TEXT("Endurance.MaxStamina"));
}

bool FBFAttributeAssetTest::RunTest(const FString& Parameters)
{
	using namespace BFAttributeAssetTestData;

	UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, PlayerCharacterClassPath);
	const UCurveTable* Curves = LoadObject<UCurveTable>(nullptr, PlayerScalingCurvesPath);
	UClass* DragonInitClass = LoadClass<UGameplayEffect>(nullptr, DragonInitEffectPath);
	if (!TestNotNull(TEXT("Player blueprint loads"), PlayerClass) || !TestNotNull(TEXT("Scaling curve table loads"), Curves) || !TestNotNull(TEXT("Dragon init effect loads"), DragonInitClass))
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
	const FRealCurve* VigorCurve = Curves->FindCurve(AssetVigorToMaxHPRow, TEXT("AttributeAssets"));
	const FRealCurve* EnduranceCurve = Curves->FindCurve(AssetEnduranceToMaxStaminaRow, TEXT("AttributeAssets"));
	if (TestNotNull(TEXT("Vigor row exists"), VigorCurve) && TestNotNull(TEXT("Endurance row exists"), EnduranceCurve))
	{
		const float Vigor = PlayerASC->GetNumericAttribute(UBFPlayerAttributeSet::GetVigorAttribute());
		const float Endurance = PlayerASC->GetNumericAttribute(UBFPlayerAttributeSet::GetEnduranceAttribute());
		TestTrue(TEXT("Vigor is set by the init asset"), Vigor > 0.f);
		TestTrue(TEXT("Endurance is set by the init asset"), Endurance > 0.f);
		TestEqual(TEXT("MaxHP is the asset curve value for Vigor"), PlayerASC->GetNumericAttribute(UBFCombatAttributeSet::GetMaxHPAttribute()), VigorCurve->Eval(Vigor));
		TestEqual(TEXT("MaxStamina is the asset curve value for Endurance"), PlayerASC->GetNumericAttribute(UBFPlayerAttributeSet::GetMaxStaminaAttribute()), EnduranceCurve->Eval(Endurance));
		TestEqual(TEXT("HP starts at MaxHP"), PlayerASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()), PlayerASC->GetNumericAttribute(UBFCombatAttributeSet::GetMaxHPAttribute()));
		TestEqual(TEXT("Stamina starts at MaxStamina"), PlayerASC->GetNumericAttribute(UBFPlayerAttributeSet::GetStaminaAttribute()), PlayerASC->GetNumericAttribute(UBFPlayerAttributeSet::GetMaxStaminaAttribute()));
	}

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
