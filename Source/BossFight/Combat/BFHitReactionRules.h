#pragma once

#include "Combat/BFHitDirection.h"
#include "Combat/BFHitGrade.h"
#include "GameplayTagContainer.h"

class UBFAttackDefinition;

struct FBFHitGradeReaction
{
	EBFHitGrade Grade = EBFHitGrade::Stagger;
	EBFHitDirection Direction = EBFHitDirection::Front;
	bool bTurnToAttacker = false;
};

namespace BFHitReactionRules
{
	BOSSFIGHT_API EBFHitGrade GetHitGrade(const UObject* SourceObject);
	BOSSFIGHT_API FBFHitGradeReaction SelectGradeReaction(EBFHitGrade Grade, EBFHitDirection HitDirection);
	BOSSFIGHT_API float GetYawToward(const FVector& VictimLocation, const FVector& AttackerLocation, float CurrentYaw);
	BOSSFIGHT_API float GetHitFromAngle(const FVector& VictimLocation, float VictimYaw, const FVector& AttackerLocation);
	BOSSFIGHT_API EBFHitDirection SelectHitDirection(float HitFromAngle, float FrontLimit, float BackLimit);
	BOSSFIGHT_API bool CanStartDuringHitReaction(const FGameplayTagContainer& OwnedTags, const FGameplayTag& HitReactTag, const FGameplayTag& CancelWindowTag);
}
