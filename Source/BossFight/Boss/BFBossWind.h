#pragma once

#include "CoreMinimal.h"
#include "BFBossWind.generated.h"

UENUM(BlueprintType)
enum class EBFBossWind : uint8
{
	WingBeat,
	Landing,
	Roar,
	Dive
};

// What one kind of movement blows.
USTRUCT(BlueprintType)
struct FBFBossWindShape
{
	GENERATED_BODY()

	// The speed of the air at the origin, at a strength of 1.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wind", meta = (ClampMin = 0.0, ClampMax = 6000.0, Units = "cm/s"))
	float Speed = 0.f;

	// The wind is gone this far from the origin.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wind", meta = (ClampMin = 1.0, Units = "cm"))
	float Reach = 3000.f;

	// 0 blows away from the origin to all sides, 1 blows the way the boss faces everywhere.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wind", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float ForwardShare = 0.f;
};

// How every gust travels and dies down.
USTRUCT(BlueprintType)
struct FBFBossWindWave
{
	GENERATED_BODY()

	// How fast the front of a gust travels. It is not the speed of the air.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wind", meta = (ClampMin = 1.0, Units = "cm/s"))
	float FrontSpeed = 6000.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wind", meta = (ClampMin = 0.01, Units = "s"))
	float RiseSeconds = 0.25f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wind", meta = (ClampMin = 0.01, Units = "s"))
	float FallSeconds = 1.f;
};

// The sand feels less of a wind that starts high over the floor.
USTRUCT(BlueprintType)
struct FBFBossWindHeight
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wind", meta = (ClampMin = 0.0, Units = "cm"))
	float WholeBelow = 600.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wind", meta = (ClampMin = 1.0, Units = "cm"))
	float NoneAbove = 2200.f;
};

// One wind on its way.
struct FBFBossWindGust
{
	// On the floor.
	FVector Origin = FVector::ZeroVector;
	// The way the boss faced, as long as the shape's ForwardShare.
	FVector2D Forward = FVector2D::ZeroVector;
	float Speed = 0.f;
	float Reach = 0.f;
	float Age = 0.f;
};
