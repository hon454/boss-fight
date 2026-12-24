#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Character/BFBossCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StateTreeAIComponent.h"

namespace BFTestBossAwakening
{
	// For a test that only needs an awake dragon: plays the last part of the awakening that runs, as the skipped intro does. The tree still ends
	// the awakening itself. BossFight.Flow.RetryAwakensAgain is the test that watches the whole of it.
	inline bool SkipToTheEnd(ABFBossCharacter& Boss)
	{
		constexpr float EndSeconds = 0.5f;
		const UAnimInstance* AnimInstance = Boss.GetMesh()->GetAnimInstance();
		const UAnimMontage* Montage = AnimInstance ? AnimInstance->GetCurrentActiveMontage() : nullptr;
		return Montage && Boss.PlayAwakenFrom(Montage->GetPlayLength() - EndSeconds, 1.f);
	}

	// The game reads the tree's state by these tags: each is on once while the tree is in its state, and off otherwise.
	inline bool DoStateTagsMatchTheTree(const ABFBossCharacter& Boss)
	{
		const UStateTreeAIComponent* Tree = Boss.GetStateTreeAI();
		const TArray<FName> States = Tree && Tree->IsRunning() ? Tree->GetActiveStateNames() : TArray<FName>();
		const auto Matches = [&Boss, &States](const FGameplayTag& Tag, const TCHAR* State)
		{
			return Boss.GetAbilitySystemComponent()->GetTagCount(Tag) == (States.Contains(State) ? 1 : 0);
		};
		return Matches(BFGameplayTags::State_Dormant, TEXT("Dormant")) && Matches(BFGameplayTags::State_Awaken, TEXT("Awaken"));
	}
}

#endif
