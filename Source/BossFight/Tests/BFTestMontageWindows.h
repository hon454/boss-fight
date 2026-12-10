#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAnimNotifyState_GrantTag.h"
#include "Animation/AnimMontage.h"
#include "GameplayTagContainer.h"

namespace BFTestMontageWindows
{
	struct FBFTestMontageWindow
	{
		float Start = 0.f;
		float End = 0.f;
	};

	inline TMap<FGameplayTag, TArray<FBFTestMontageWindow>> ReadGrantTagWindows(const UAnimMontage& Montage)
	{
		TMap<FGameplayTag, TArray<FBFTestMontageWindow>> Windows;
		for (const FAnimNotifyEvent& Event : Montage.Notifies)
		{
			if (const UBFAnimNotifyState_GrantTag* GrantTag = Cast<UBFAnimNotifyState_GrantTag>(Event.NotifyStateClass))
			{
				Windows.FindOrAdd(GrantTag->GrantedTag).Add({ Event.GetTriggerTime(), Event.GetEndTriggerTime() });
			}
		}
		return Windows;
	}
}

#endif
