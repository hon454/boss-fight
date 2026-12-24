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

	// The montage's first window of the tag. Tests take their moments from here, so that moving a window does not break them.
	inline FBFTestMontageWindow FindWindow(const UAnimMontage& Montage, const FGameplayTag& Tag)
	{
		const TArray<FBFTestMontageWindow> Found = ReadGrantTagWindows(Montage).FindRef(Tag);
		return ensureMsgf(Found.Num() > 0, TEXT("%s has no %s window"), *Montage.GetName(), *Tag.ToString()) ? Found[0] : FBFTestMontageWindow();
	}
}

#endif
