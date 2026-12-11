#pragma once

#include "Engine/DataAsset.h"
#include "BFBossLookAtSettings.generated.h"

UENUM(BlueprintType)
enum class EBFBossLookAtBeyondLimit : uint8
{
	HoldAtLimit,
	ReturnForward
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

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossLookAtSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At")
	FBFBossLookAtLimits Limits;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At", meta = (ClampMin = 0.0, Units = "deg/s"))
	float FollowSpeedDegreesPerSecond = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At", meta = (ClampMin = 0.0, Units = "s"))
	float AlphaBlendSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At")
	FName PivotBone;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At", meta = (Units = "cm"))
	FVector TargetOffset = FVector::ZeroVector;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At", meta = (ClampMin = 0.0, Units = "cm"))
	float AimDistance = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look At", meta = (ClampMin = 0.0))
	TArray<float> ChainShares;
};
