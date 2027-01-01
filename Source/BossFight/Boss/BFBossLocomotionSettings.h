#pragma once

#include "Engine/DataAsset.h"
#include "BFBossLocomotionSettings.generated.h"

class UAnimMontage;

USTRUCT(BlueprintType)
struct BOSSFIGHT_API FBFBossPaw
{
	GENERATED_BODY()

	// The dust and the sound of a step come from the floor under this bone.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Paw")
	FName FloorBone;

	// The lowest of these is the height of the paw.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Paw")
	TArray<FName> ToeBones;

	// The height of the paw while it stands on the floor.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Paw", meta = (ClampMin = 0.0, Units = "cm"))
	float StandingHeight = 0.f;
};

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossLocomotionSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> WalkMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> TurnLeftMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> TurnRightMontage;

	// Smaller turns (the 45-degree clips). Used up to TurnSmallMaxAngle; the turns above play TurnLeft/RightMontage.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> TurnSmallLeftMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TObjectPtr<UAnimMontage> TurnSmallRightMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Turn", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float TurnStartAngle = 45.f;

	// A turn of at most this angle plays the small turn montage of its side, a larger one the 90-degree montage.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Turn", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float TurnSmallMaxAngle = 60.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Turn", meta = (ClampMin = 0.0, Units = "s"))
	float TurnInterruptibleBeforeEnd = 0.75f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Turn")
	FName TurnWarpTargetName = TEXT("BossTurn");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Turn", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float TurnWarpMaxAngle = 180.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Walk", meta = (ClampMin = 0.0, Units = "deg/s"))
	float WalkSteeringRate = 30.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Walk", meta = (ClampMin = 0.0, Units = "s"))
	float WalkBlendOut = 0.4f;

	// How far the walk still carries the boss after it ends. The walk ends this much before the stop distance.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Walk", meta = (ClampMin = 0.0, Units = "cm"))
	float WalkStopTravel = 0.f;

	// The paws that a stopped walk still puts down. The bones and the values below are those of build_dragon_ground_fx.py (PAWS, PLANTED, STEP_RISE,
	// CONTACT_GAP), so a step that the stop cuts off is found as the steps of the walk are.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Walk Stop")
	TArray<FBFBossPaw> Paws = {
		{ TEXT("MetaCarpals_l"), { TEXT("Middle_01_l"), TEXT("Index_01_l"), TEXT("Thumb_01_l") }, 30.f },
		{ TEXT("MetaCarpals_r"), { TEXT("Middle_01_r"), TEXT("Index_01_r"), TEXT("Thumb_01_r") }, 30.f },
		{ TEXT("Ball_l"), { TEXT("Toe_01_l"), TEXT("Toe_02_l"), TEXT("Toe_03_l") }, 24.f },
		{ TEXT("Ball_r"), { TEXT("Toe_01_r"), TEXT("Toe_02_r"), TEXT("Toe_03_r") }, 24.f } };

	// A paw this much over its standing height is in the air.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Walk Stop", meta = (ClampMin = 0.0, Units = "cm"))
	float PawStepRise = 15.f;

	// A paw this close to its standing height is down.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Walk Stop", meta = (ClampMin = 0.0, Units = "cm"))
	float PawContactGap = 6.f;

	// The walk's own steps are heard up to this much after the paw comes down. A stopped walk plays them no more, so a step due this soon counts as
	// a paw in the air.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Walk Stop", meta = (ClampMin = 0.0, Units = "s"))
	float PawStepLead = 0.1f;

	// The boss is in the air while all of these are higher than AirborneFootHeight.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fall")
	TArray<FName> FootBones = { TEXT("MetaCarpals_l"), TEXT("MetaCarpals_r"), TEXT("Ball_l"), TEXT("Ball_r") };

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fall", meta = (ClampMin = 0.0, Units = "cm"))
	float AirborneFootHeight = 100.f;

	// The bone whose height falls by gravity.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fall")
	FName BodyBone = TEXT("Pelvis");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fall", meta = (ClampMin = 0.1))
	float DeathFallGravityScale = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fall", meta = (ClampMin = 0.0, Units = "cm/s"))
	float DeathFallMaxRiseSpeed = 800.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fall", meta = (ClampMin = 0.0, Units = "cm/s"))
	float DeathFallMaxGlideSpeed = 2000.f;

	// The boss keeps the ground speed of its jump and loses this much of it per second.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fall", meta = (ClampMin = 0.0, Units = "CentimetersPerSecondSquared"))
	float DeathFallGlideDeceleration = 1300.f;
};
