#pragma once

#include "Engine/DataAsset.h"
#include "BFBossBodyPushOutSettings.generated.h"

UENUM(BlueprintType)
enum class EBFBodyPushDirection : uint8
{
	// Away from the nearest point of the body. A moving body carries the player along.
	AwayFromBody,

	// Beside or behind a moving body, so that it goes past. Away from a body that stands still.
	AroundMotion
};

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossBodyPushOutSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	// Off moves the player all the way out in one frame.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Push Out")
	bool bLimitPushSpeed = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Push Out", meta = (ClampMin = 1.0, Units = "cm/s", EditCondition = "bLimitPushSpeed"))
	float MaxPushSpeed = 1800.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Push Out")
	EBFBodyPushDirection PushDirection = EBFBodyPushDirection::AwayFromBody;

	// A body slower than this pushes away from itself.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Push Out|Around Motion", meta = (ClampMin = 0.0, Units = "cm/s", EditCondition = "PushDirection == EBFBodyPushDirection::AroundMotion"))
	float MinMotionSpeed = 300.f;

	// When every way around is longer than this, the body pushes away from itself.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Push Out|Around Motion", meta = (ClampMin = 0.0, Units = "cm", EditCondition = "PushDirection == EBFBodyPushDirection::AroundMotion"))
	float MaxDetour = 400.f;

	// The chosen way around is kept until the player has been clear of the bodies for this long.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Push Out|Around Motion", meta = (ClampMin = 0.0, Units = "s", EditCondition = "PushDirection == EBFBodyPushDirection::AroundMotion"))
	float ContactMemory = 0.2f;

	// Starts to move the player aside before a moving body arrives. Zero waits for the contact.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Push Out|Early", meta = (ClampMin = 0.0, Units = "s", EditCondition = "PushDirection == EBFBodyPushDirection::AroundMotion"))
	float EarlyLookAheadSeconds = 0.f;

	// While the boss attacks, its bodies push at contact only.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Push Out|Early", meta = (EditCondition = "EarlyLookAheadSeconds > 0"))
	bool bNoEarlyPushInAttacks = false;

	// Multiplies the speed that would leave the body's path just as the body arrives.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Push Out|Early", meta = (ClampMin = 0.0, EditCondition = "EarlyLookAheadSeconds > 0"))
	float EarlyStrength = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Push Out|Early", meta = (ClampMin = 0.0, Units = "cm/s", EditCondition = "EarlyLookAheadSeconds > 0"))
	float EarlyMaxSpeed = 1200.f;

	// How fast the early push starts and stops, in cm/s per second.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Push Out|Early", meta = (ClampMin = 1.0, EditCondition = "EarlyLookAheadSeconds > 0"))
	float EarlyAcceleration = 15000.f;

	// A longer way to the side is left to the push at contact.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Push Out|Early", meta = (ClampMin = 0.0, Units = "cm", EditCondition = "EarlyLookAheadSeconds > 0"))
	float EarlyMaxDistance = 200.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Push Out", meta = (ClampMin = 0.0, Units = "cm"))
	float Separation = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Push Out", meta = (ClampMin = 1, ClampMax = 16))
	int32 MaxIterations = 8;

	// Bodies on these bones neither block nor push the player. The player's weapon still hits them.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bodies")
	TArray<FName> PassThroughBones;

	// How far a body's surface may leave the mesh. Read by the script that builds the physics asset.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bodies", meta = (ClampMin = 0.0, Units = "cm"))
	float MaxShapeDeviation = 25.f;
};
