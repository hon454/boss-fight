#include "Animation/BFAnimGraphNodes_BossHitReaction.h"

#define LOCTEXT_NAMESPACE "BFBossHitReaction"

FText UBFAnimGraphNode_BossFlinch::GetControllerDescription() const
{
	return LOCTEXT("Flinch", "BF Boss Flinch");
}

FText UBFAnimGraphNode_BossFlinch::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	return GetControllerDescription();
}

FText UBFAnimGraphNode_BossHoldFeet::GetControllerDescription() const
{
	return LOCTEXT("HoldFeet", "BF Boss Hold Feet");
}

FText UBFAnimGraphNode_BossHoldFeet::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	return GetControllerDescription();
}

#undef LOCTEXT_NAMESPACE
