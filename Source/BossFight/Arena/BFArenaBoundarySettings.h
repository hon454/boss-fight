#pragma once

#include "Engine/DataAsset.h"
#include "BFArenaBoundarySettings.generated.h"

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFArenaBoundarySettings : public UDataAsset
{
	GENERATED_BODY()

public:
	// The player stops at this circle. The circle that stops the boss and the reach check follow it.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boundary", meta = (ClampMin = 1.0, Units = "cm"))
	float Radius = 7500.f;

	// How far inside the circle a move of the boss has to end.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boundary", meta = (ClampMin = 0.0, Units = "cm"))
	float BodyMargin = 1500.f;

	// How far inside the circle the root of the boss is stopped.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boundary", meta = (ClampMin = 0.0, Units = "cm"))
	float BossMargin = 900.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rings", meta = (ClampMin = 1.0, Units = "cm"))
	float RingHeight = 1000.f;

	// Grows outward only.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rings", meta = (ClampMin = 1.0, Units = "cm"))
	float RingThickness = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rings", meta = (ClampMin = 3))
	int32 RingSegments = 72;
};
