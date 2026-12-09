#pragma once

#include "Combat/BFHitDirection.h"
#include "GameplayTagContainer.h"

namespace BFHitReactionRules
{
	BOSSFIGHT_API float GetHitFromAngle(const FVector& VictimLocation, float VictimYaw, const FVector& AttackerLocation);
	BOSSFIGHT_API EBFHitDirection SelectHitDirection(float HitFromAngle, float FrontLimit, float BackLimit);
	BOSSFIGHT_API bool CanStartDuringHitReaction(const FGameplayTagContainer& OwnedTags, const FGameplayTag& HitReactTag, const FGameplayTag& CancelWindowTag);
}
