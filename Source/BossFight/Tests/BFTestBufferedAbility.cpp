#include "Tests/BFTestBufferedAbility.h"

#if WITH_EDITOR

#include "AbilitySystem/BFGameplayTags.h"

UBFTestBufferedAbility::UBFTestBufferedAbility()
{
	InputBufferBlockingTags.AddTag(BFGameplayTags::State_Attack);
	InputCancelWindowTag = BFGameplayTags::State_CancelWindow_Attack;
}

bool UBFTestBufferedAbility::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	return bCanPayCost;
}

UBFTestBufferedDodgeAbility::UBFTestBufferedDodgeAbility()
{
	InputBufferBlockingTags.AddTag(BFGameplayTags::State_Dodge);
	InputCancelWindowTag = BFGameplayTags::State_CancelWindow_Dodge;
	InputWindowTag = BFGameplayTags::State_InputWindow_Dodge;
}

#endif
