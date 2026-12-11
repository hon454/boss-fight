#pragma once

#include "Combat/BFLockOnTargeting.h"
#include "Engine/DataAsset.h"
#include "BFLockOnSettings.generated.h"

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFLockOnSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	FBFLockOnSwitchInputSettings GetSwitchInputSettings() const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Acquire", meta = (ClampMin = 0.0, Units = "cm"))
	float MaxDistance = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Acquire", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float MaxViewAngleDegrees = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Release", meta = (ClampMin = 0.0, Units = "cm"))
	float BreakDistance = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Facing", meta = (ClampMin = 0.0))
	float YawTurnSpeed = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Facing", meta = (ClampMin = 0.0, Units = "cm"))
	float MinFacingHorizontalDistance = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Switch", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float SwitchStickThreshold = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Switch", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float SwitchStickRearmThreshold = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Switch", meta = (ClampMin = 0.0, Units = "deg"))
	float SwitchMouseYawDegrees = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Switch", meta = (ClampMin = 0.0, Units = "s"))
	float SwitchMouseWindowSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Switch", meta = (ClampMin = 0.0, Units = "s"))
	float SwitchIntervalSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Marker", meta = (ClampMin = 0.0, Units = "cm"))
	float MarkerRadius = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Marker")
	FColor MarkerColor = FColor::White;
};
