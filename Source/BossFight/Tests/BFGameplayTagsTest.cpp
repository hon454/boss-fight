#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFGameplayTags.h"
#include "GameplayTagsManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFNativeTagsTest, "BossFight.GASSkeleton.NativeTags",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFNativeTagsTest::RunTest(const FString& Parameters)
{
	UGameplayTagsManager& Manager = UGameplayTagsManager::Get();

	for (const FGameplayTag& Tag : BFGameplayTags::GetAllTags())
	{
		TestTrue(FString::Printf(TEXT("%s is valid"), *Tag.ToString()), Tag.IsValid());
		TestEqual(TEXT("Tag manager resolves the tag by name"), Manager.RequestGameplayTag(Tag.GetTagName(), false), Tag);
	}

	const FGameplayTag GameplayCueRoot = Manager.RequestGameplayTag(TEXT("GameplayCue"), false);
	TestTrue(TEXT("GameplayCue root is registered"), GameplayCueRoot.IsValid());

#if WITH_EDITORONLY_DATA
	if (const TSharedPtr<FGameplayTagNode> CueNode = Manager.FindTagNode(GameplayCueRoot))
	{
		for (const FName SourceName : CueNode->GetAllSourceNames())
		{
			const FGameplayTagSource* Source = Manager.FindTagSource(SourceName);
			TestTrue(FString::Printf(TEXT("GameplayCue root comes from a native declaration, found source %s"), *SourceName.ToString()),
				Source && Source->SourceType == EGameplayTagSourceType::Native);
		}
	}

	for (const FGameplayTag& Root : BFGameplayTags::GetRootTags())
	{
		FGameplayTagContainer Family = Manager.RequestGameplayTagChildren(Root);
		Family.AddTag(Root);
		for (const FGameplayTag& Tag : Family)
		{
			const TSharedPtr<FGameplayTagNode> Node = Manager.FindTagNode(Tag);
			if (!TestTrue(FString::Printf(TEXT("%s has a tag node"), *Tag.ToString()), Node.IsValid()) || !Node->IsExplicitTag())
			{
				continue;
			}
			for (const FName SourceName : Node->GetAllSourceNames())
			{
				const FGameplayTagSource* Source = Manager.FindTagSource(SourceName);
				TestTrue(FString::Printf(TEXT("%s comes only from native declarations, found source %s"), *Tag.ToString(), *SourceName.ToString()),
					Source && Source->SourceType == EGameplayTagSourceType::Native);
			}
		}
	}
#endif

	return true;
}

#endif
