#pragma once

#include "CoreMinimal.h"
#include "BFBoneSweepShape.generated.h"

USTRUCT(BlueprintType)
struct FBFBoneSweepShape
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Sweep")
	FName Bone;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Sweep", meta = (Units = "cm"))
	FVector Offset = FVector::ZeroVector;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Sweep")
	FName EndBone;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Sweep", meta = (Units = "cm"))
	FVector EndOffset = FVector::ZeroVector;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Sweep", meta = (ClampMin = 0.0, Units = "cm"))
	float Radius = 0.f;

	bool IsCapsule() const { return !EndBone.IsNone(); }
};

// The shapes one hit window sweeps. An attack whose windows hit with different body parts keeps one list per window.
USTRUCT(BlueprintType)
struct FBFBoneSweepShapeList
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Sweep")
	TArray<FBFBoneSweepShape> Shapes;
};
