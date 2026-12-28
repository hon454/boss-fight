#pragma once

#include "Boss/BFBossMouth.h"
#include "Engine/DataAsset.h"
#include "BFBossLookAtSettings.generated.h"

UENUM(BlueprintType)
enum class EBFBossLookAtBeyondLimit : uint8
{
	HoldAtLimit,
	ReturnForward
};

// What an attack's look-at window aims at.
UENUM(BlueprintType)
enum class EBFBossLookAtAim : uint8
{
	// The target, wherever it goes.
	FollowTarget,
	// The place the target had when the window opened.
	KeepPoint,
	// The angles from the body the head had when the window opened.
	KeepAngles,
	// The target from side to side. Up and down the head keeps the angle it had when the window opened.
	FollowSideways
};

USTRUCT(BlueprintType)
struct FBFBossLookAtLimits
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float YawLimitDegrees = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At", meta = (ClampMin = 0.0, ClampMax = 90.0, Units = "deg"))
	float PitchUpLimitDegrees = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At", meta = (ClampMin = 0.0, ClampMax = 90.0, Units = "deg"))
	float PitchDownLimitDegrees = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At")
	EBFBossLookAtBeyondLimit BeyondLimit = EBFBossLookAtBeyondLimit::HoldAtLimit;
};

// How a target close to the head is aimed at. Both distances leave a target alone that is farther away. 0 turns them off.
USTRUCT(BlueprintType)
struct FBFBossLookAtNearest
{
	GENERATED_BODY()

	// Up and down, a target nearer to the boss's origin than this is aimed at as if it stood this far away.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At", meta = (ClampMin = 0.0, Units = "cm"))
	float PitchDistance = 0.f;

	// From side to side, a target less far ahead of the mouth than this is aimed at as if it stood this far ahead, at the same distance to the side.
	// The direction to a target under the head turns around with every small move of the head, so the head would tremble.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At", meta = (ClampMin = 0.0, Units = "cm"))
	float YawDistance = 0.f;
};

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossLookAtSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At")
	FBFBossLookAtLimits Limits;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At", meta = (ClampMin = 0.0, Units = "deg/s"))
	float FollowSpeedDegreesPerSecond = 0.f;

	// How long the head takes to come up to the follow speed, and to stop from it. 0 starts and stops at once.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At", meta = (ClampMin = 0.0, Units = "s"))
	float FollowEaseSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At", meta = (ClampMin = 0.0, Units = "s"))
	float AlphaBlendSeconds = 0.f;

	// How long the look-at takes to let go after its window closes. 0 uses AlphaBlendSeconds. The head holds its last aim
	// while it lets go, so only the weight moves.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At", meta = (ClampMin = 0.0, Units = "s"))
	float AlphaBlendOutSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At")
	FName PivotBone;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At", meta = (Units = "cm"))
	FVector TargetOffset = FVector::ZeroVector;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At")
	FBFBossLookAtNearest Nearest;

	// When set, the look-at turns the head so the line Mouth.Lean picks inside the mouth, leaving from MouthOrigin, points at the target, instead of
	// the head's forward direction from the pivot. The rig still aims the head's forward direction; the aim point moves by the angle
	// between the two.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At")
	FBFBossMouth Mouth;

	// The mouth's line is taken with the lower jaw at this turn from its reference pose, in the upper jaw bone's space, such as
	// the opening at the frame a shot leaves. A fixed opening holds the head still while the jaw snaps open; following the live jaw
	// swings the head by Lean of every snap (impl-1, 2026-12-17: 47 degrees in 0.25 s before the first shot).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At")
	FRotator MouthOpening = FRotator::ZeroRotator;

	// The bone or socket the mouth's line leaves from, such as the one a shot spawns at. None uses the pivot.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At")
	FName MouthOrigin;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At", meta = (ClampMin = 0.0, Units = "cm"))
	float AimDistance = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At", meta = (ClampMin = 0.0))
	TArray<float> ChainShares;

	// How far the neck goes up at its root. It keeps the jaw off the floor when the head looks down at the target. The head still aims at the target.
	// In an attack it is the value before the weight of the look-at window multiplies it.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At", meta = (ClampMin = 0.0, ClampMax = 45.0, Units = "deg"))
	float NeckLiftDegrees = 0.f;
};
