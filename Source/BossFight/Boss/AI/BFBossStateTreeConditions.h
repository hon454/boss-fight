#pragma once

#include "GameplayTagContainer.h"
#include "StateTreeConditionBase.h"
#include "StateTreeExecutionContext.h"
#include "StateTreeTypes.h"
#include "BFBossStateTreeConditions.generated.h"

class ABFBossCharacter;
class UBFBossPatternSet;

USTRUCT()
struct FBFStateTreeAbsoluteAngleCompareInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Input", meta = (Units = "deg"))
	float SignedAngle = 0.f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Units = "deg"))
	float Threshold = 0.f;
};

// Compares how far off an angle is, ignoring its side: |SignedAngle| against Threshold.
USTRUCT(meta = (DisplayName = "Absolute Angle Compare", Category = "Boss"))
struct FBFStateTreeCondition_AbsoluteAngleCompare : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFStateTreeAbsoluteAngleCompareInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	UE::StateTree::EComparisonOperator Operator = UE::StateTree::EComparisonOperator::GreaterOrEqual;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bInvert = false;
};

USTRUCT()
struct FBFStateTreeHasEligiblePatternInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<ABFBossCharacter> Boss;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UBFBossPatternSet> PatternSet;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<AActor> Target;

	UPROPERTY(EditAnywhere, Category = "Input", meta = (Units = "cm"))
	float Distance = 0.f;

	UPROPERTY(EditAnywhere, Category = "Input", meta = (Units = "deg"))
	float SignedAngle = 0.f;
};

// True when a pattern of the set passes its distance, angle and cooldown checks and has weight. Draws no random number.
USTRUCT(meta = (DisplayName = "Has Eligible Pattern", Category = "Boss"))
struct FBFStateTreeCondition_HasEligiblePattern : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFStateTreeHasEligiblePatternInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bInvert = false;
};

USTRUCT()
struct FBFStateTreeHasOwnedTagInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AActor> Actor;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	FGameplayTag Tag;
};

// True when the actor's ability system has the tag now. The engine's Has Tag reads a bound container, and a container that a
// global task outputs is copied at the start of the tick: a tag added or removed by a task in the same tick would be missed.
USTRUCT(meta = (DisplayName = "Has Owned Tag", Category = "Boss"))
struct FBFStateTreeCondition_HasOwnedTag : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFStateTreeHasOwnedTagInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bInvert = false;
};
