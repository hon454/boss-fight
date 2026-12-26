#pragma once

#include "GameplayTagContainer.h"
#include "StateTreeConditionBase.h"
#include "StateTreeExecutionContext.h"
#include "StateTreeTypes.h"
#include "BFBossStateTreeConditions.generated.h"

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

USTRUCT()
struct FBFStateTreeCanReachInArenaInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AActor> Actor;

	// The move's direction from where the actor faces: 0 is ahead, 90 its right, 180 behind.
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Units = "deg"))
	float Direction = 0.f;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = 0.0, Units = "cm"))
	float Distance = 0.f;
};

// True when a straight level move of the actor ends far enough inside the arena boundary. Each failed test leaves one line in the log:
// put it where only a move that is wanted otherwise is tested. The engine tests every enter condition of a state, also after one failed.
// An inverted test leaves no line: it asks about a move that is not wanted here.
USTRUCT(meta = (DisplayName = "Can Reach In Arena", Category = "Boss"))
struct FBFStateTreeCondition_CanReachInArena : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FBFStateTreeCanReachInArenaInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bInvert = false;
};
