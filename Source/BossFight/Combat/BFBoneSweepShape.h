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
