#pragma once

#include "AnimGraphNode_SkeletalControlBase.h"
#include "Boss/BFAnimNodes_BossHitReaction.h"
#include "BFAnimGraphNodes_BossHitReaction.generated.h"

UCLASS()
class UBFAnimGraphNode_BossFlinch : public UAnimGraphNode_SkeletalControlBase
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Settings")
	FBFAnimNode_BossFlinch Node;

	virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;

protected:
	virtual FText GetControllerDescription() const override;
	virtual const FAnimNode_SkeletalControlBase* GetNode() const override { return &Node; }
};

UCLASS()
class UBFAnimGraphNode_BossHoldFeet : public UAnimGraphNode_SkeletalControlBase
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Settings")
	FBFAnimNode_BossHoldFeet Node;

	virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;

protected:
	virtual FText GetControllerDescription() const override;
	virtual const FAnimNode_SkeletalControlBase* GetNode() const override { return &Node; }
};
