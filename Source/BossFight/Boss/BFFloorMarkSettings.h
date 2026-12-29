#pragma once

#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "BFFloorMarkSettings.generated.h"

class UBFBossClawTrailSettings;
class UMaterialInterface;

USTRUCT(BlueprintType)
struct FBFFloorMarkShape
{
	GENERATED_BODY()

	// A decal material that reads the decal's color alpha and lifetime. U runs along the length.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mark")
	TObjectPtr<UMaterialInterface> Material;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mark", meta = (ClampMin = 1.0, Units = "cm"))
	float HalfLength = 200.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mark", meta = (ClampMin = 1.0, Units = "cm"))
	float HalfWidth = 200.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mark", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Opacity = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mark", meta = (ClampMin = 0.0, Units = "s"))
	float AppearSeconds = 0.f;
};

// One mark where a cue happens, turned at random.
USTRUCT(BlueprintType)
struct FBFFloorMarkSpot
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spot", meta = (Categories = "GameplayCue"))
	FGameplayTag Cue;

	// The mark lies under this bone of the cue's target. Without a bone it lies under the cue's location.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spot")
	FName Bone;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spot")
	FBFFloorMarkShape Shape;
};

// Marks where the effects of a looping cue, which point along their fire, touch the floor.
USTRUCT(BlueprintType)
struct FBFFloorMarkStream
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stream", meta = (Categories = "GameplayCue"))
	FGameplayTag Cue;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stream")
	FBFFloorMarkShape Shape;

	// From the axis of the fire to its edge.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stream", meta = (ClampMin = 0.0, ClampMax = 60.0, Units = "deg"))
	float SpreadDegrees = 8.f;

	// How far over the floor the fire goes.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stream", meta = (ClampMin = 1.0, Units = "cm"))
	float Reach = 3000.f;

	// Two marks of one stream lie at least this far apart.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stream", meta = (ClampMin = 50.0, Units = "cm"))
	float Spacing = 500.f;
};

// A mark along the way that a paw slides after it has landed with one of the cues.
USTRUCT(BlueprintType)
struct FBFFloorMarkSlide
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Slide", meta = (Categories = "GameplayCue"))
	FGameplayTagContainer Cues;

	// The paws that leave marks, and their claws.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Slide")
	TObjectPtr<const UBFBossClawTrailSettings> Claws;

	// HalfLength is the least of a mark. A longer way makes the mark longer.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Slide")
	FBFFloorMarkShape Shape;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Slide", meta = (ClampMin = 1.0, Units = "cm"))
	float MaxHalfLength = 400.f;

	// A shorter way leaves no mark.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Slide", meta = (ClampMin = 0.0, Units = "cm"))
	float MinWay = 120.f;

	// A paw that is slower has stopped.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Slide", meta = (ClampMin = 0.0, Units = "cm/s"))
	float StillSpeed = 300.f;

	// A paw that has risen this far since it landed has left the floor.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Slide", meta = (ClampMin = 1.0, Units = "cm"))
	float LiftHeight = 30.f;
};

// The marks that a fight leaves on the floor until it ends. The cues that leave them hold this asset.
UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFFloorMarkSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	// Past this many the oldest mark fades.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Marks", meta = (ClampMin = 1, ClampMax = 100))
	int32 MaxMarks = 40;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Marks", meta = (ClampMin = 0.1, Units = "s"))
	float FadeOutSeconds = 8.f;

	// How far a mark reaches up and down from the floor. The engine fades the last quarter.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Marks", meta = (ClampMin = 1.0, Units = "cm"))
	float HalfHeight = 28.f;

	// A cue that happens higher over the floor leaves no mark.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Marks", meta = (ClampMin = 1.0, Units = "cm"))
	float MaxHeightOfSpot = 400.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Marks")
	TArray<FBFFloorMarkSpot> Spots;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Marks")
	TArray<FBFFloorMarkStream> Streams;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Marks")
	TArray<FBFFloorMarkSlide> Slides;
};
