#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFGameplayTags.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Input/BFInputConfig.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputConfigAssetTest, "BossFight.MovementAndCamera.InputConfigAsset",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFInputConfigAssetTestData
{
	const TCHAR* InputConfigPath = TEXT("/Game/_BossFight/Input/DA_InputConfig.DA_InputConfig");
	const TCHAR* MappingContextPath = TEXT("/Game/_BossFight/Input/IMC_Player.IMC_Player");

	const UInputAction* FindAbilityInputAction(const UBFInputConfig& Config, const FGameplayTag& InputTag)
	{
		for (const FBFInputTagMapping& Mapping : Config.AbilityInputMappings)
		{
			if (Mapping.InputTag.MatchesTagExact(InputTag))
			{
				return Mapping.InputAction;
			}
		}
		return nullptr;
	}
}

bool FBFInputConfigAssetTest::RunTest(const FString& Parameters)
{
	using namespace BFInputConfigAssetTestData;

	const UBFInputConfig* Config = LoadObject<UBFInputConfig>(nullptr, InputConfigPath);
	if (!TestNotNull(TEXT("Input config asset loads"), Config))
	{
		return false;
	}

	const FGameplayTag NativeTags[] = { BFGameplayTags::InputTag_Move, BFGameplayTags::InputTag_Look_Stick, BFGameplayTags::InputTag_Look_Mouse, BFGameplayTags::InputTag_LockOn, BFGameplayTags::InputTag_Walk };
	for (const FGameplayTag& Tag : NativeTags)
	{
		TestNotNull(FString::Printf(TEXT("%s has an input action"), *Tag.ToString()), Config->FindNativeInputAction(Tag));
	}
	TestNotNull(TEXT("InputTag.Dodge has an input action on the ability tag path"), FindAbilityInputAction(*Config, BFGameplayTags::InputTag_Dodge));
	TestTrue(TEXT("Dodge long press threshold is set"), Config->DodgeLongPressSeconds > 0.f);

	const UInputAction* AttackLight = FindAbilityInputAction(*Config, BFGameplayTags::InputTag_Attack_Light);
	if (!TestNotNull(TEXT("InputTag.Attack.Light has an input action on the ability tag path"), AttackLight))
	{
		return false;
	}
	TestEqual(TEXT("InputTag.Attack.Light is bound to IA_AttackLight"), AttackLight->GetFName(), FName(TEXT("IA_AttackLight")));

	const UInputMappingContext* MappingContext = LoadObject<UInputMappingContext>(nullptr, MappingContextPath);
	if (!TestNotNull(TEXT("Player mapping context loads"), MappingContext))
	{
		return false;
	}
	TArray<FKey> AttackLightKeys;
	for (const FEnhancedActionKeyMapping& Mapping : MappingContext->GetMappings())
	{
		if (Mapping.Action == AttackLight)
		{
			AttackLightKeys.Add(Mapping.Key);
		}
	}
	TestTrue(TEXT("IA_AttackLight is on the left mouse button"), AttackLightKeys.Contains(EKeys::LeftMouseButton));
	TestTrue(TEXT("IA_AttackLight is on the gamepad right shoulder"), AttackLightKeys.Contains(EKeys::Gamepad_RightShoulder));

	// Q-007: the pause button is a native action on Esc and the gamepad's Menu button, and only on those.
	const UInputAction* Pause = Config->FindNativeInputAction(BFGameplayTags::InputTag_Pause);
	if (!TestNotNull(TEXT("InputTag.Pause has an input action"), Pause))
	{
		return false;
	}
	TestEqual(TEXT("InputTag.Pause is bound to IA_Pause"), Pause->GetFName(), FName(TEXT("IA_Pause")));
	TestEqual(TEXT("IA_Pause is a button"), Pause->ValueType, EInputActionValueType::Boolean);
	TestNull(TEXT("InputTag.Pause is not on the ability tag path"), FindAbilityInputAction(*Config, BFGameplayTags::InputTag_Pause));
	TArray<FKey> PauseKeys;
	for (const FEnhancedActionKeyMapping& Mapping : MappingContext->GetMappings())
	{
		if (Mapping.Action == Pause)
		{
			PauseKeys.AddUnique(Mapping.Key);
		}
	}
	TestTrue(TEXT("IA_Pause is on Esc"), PauseKeys.Contains(EKeys::Escape));
	TestTrue(TEXT("IA_Pause is on the gamepad Menu button"), PauseKeys.Contains(EKeys::Gamepad_Special_Right));
	TestEqual(TEXT("IA_Pause keys"), PauseKeys.Num(), 2);

	return true;
}

#endif
