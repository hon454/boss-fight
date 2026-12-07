#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFGameplayTags.h"
#include "InputAction.h"
#include "Input/BFInputConfig.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputConfigAssetTest, "BossFight.MovementAndCamera.InputConfigAsset",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFInputConfigAssetTestData
{
	const TCHAR* InputConfigPath = TEXT("/Game/_BossFight/Input/DA_InputConfig.DA_InputConfig");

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

	return true;
}

#endif
