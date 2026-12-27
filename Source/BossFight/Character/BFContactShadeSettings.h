#pragma once

#include "Engine/DataAsset.h"
#include "BFContactShadeSettings.generated.h"

class UMaterialInterface;

USTRUCT(BlueprintType)
struct FBFContactShadeSpot
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spot")
	FName Bone;

	// How far down from the bone the spot reaches. It fades toward that height.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spot", meta = (ClampMin = 1.0, Units = "cm"))
	float Reach = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spot", meta = (ClampMin = 1.0, Units = "cm"))
	float HalfWidth = 100.f;

	// In the middle of the spot, with the bone at the floor.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spot", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Opacity = 0.9f;
};

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFContactShadeSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	// A decal material with the scalar parameters Reach and Strength.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Contact Shade")
	TObjectPtr<UMaterialInterface> Material;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Contact Shade")
	TArray<FBFContactShadeSpot> Spots;
};
