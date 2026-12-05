#pragma once

#include "Engine/DataAsset.h"
#include "BFCameraSettings.generated.h"

class UCameraAsset;

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFCameraSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraAsset> CameraAsset;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look", meta = (ClampMin = -89.0, ClampMax = 89.0, Units = "deg"))
	float PitchMin = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look", meta = (ClampMin = -89.0, ClampMax = 89.0, Units = "deg"))
	float PitchMax = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look|Stick", meta = (ClampMin = 0.0, Units = "deg/s"))
	float StickYawRate = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look|Stick", meta = (ClampMin = 0.0, Units = "deg/s"))
	float StickPitchRate = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look|Mouse", meta = (ClampMin = 0.0))
	float MouseYawDegreesPerUnit = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look|Mouse", meta = (ClampMin = 0.0))
	float MousePitchDegreesPerUnit = 0.f;
};
