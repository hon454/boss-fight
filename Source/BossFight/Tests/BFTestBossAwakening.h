#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Character/BFBossCharacter.h"
#include "Components/SkeletalMeshComponent.h"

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
}

#endif
