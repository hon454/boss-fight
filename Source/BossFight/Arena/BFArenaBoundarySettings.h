#pragma once

#include "Engine/DataAsset.h"
#include "BFArenaBoundarySettings.generated.h"

class UMaterialInterface;

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFArenaBoundarySettings : public UDataAsset
{
	GENERATED_BODY()

public:
	// The player stops at this circle. The curb, the wall, the circle that stops the boss and the reach check all follow it.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boundary", meta = (ClampMin = 1.0, Units = "cm"))
	float Radius = 5000.f;

	// How far inside the circle a move of the boss has to end.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boundary", meta = (ClampMin = 0.0, Units = "cm"))
	float BodyMargin = 1800.f;

	// How far inside the circle the root of the boss is stopped.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boundary", meta = (ClampMin = 0.0, Units = "cm"))
	float BossMargin = 900.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wall", meta = (ClampMin = 1.0, Units = "cm"))
	float CurbHeight = 30.f;

	// From the circle to the wall. The camera of a player at the curb needs this space, and so does the tail of a boss at its own circle.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wall", meta = (ClampMin = 0.0, Units = "cm"))
	float WallSetback = 2600.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wall", meta = (ClampMin = 1.0, Units = "cm"))
	float WallHeight = 1000.f;

	// Of the wall and the curb. Grows outward only.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wall", meta = (ClampMin = 1.0, Units = "cm"))
	float WallThickness = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wall", meta = (ClampMin = 3))
	int32 WallSegments = 72;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wall")
	TObjectPtr<UMaterialInterface> WallMaterial;
};
