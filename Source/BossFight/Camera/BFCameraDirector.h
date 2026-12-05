#pragma once

#include "Core/CameraDirector.h"
#include "BFCameraDirector.generated.h"

class UCameraRigAsset;

UCLASS(meta = (DisplayName = "BF Camera Director"))
class UBFCameraDirector : public UCameraDirector
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Rigs")
	TObjectPtr<UCameraRigAsset> FreeRig;

	UPROPERTY(EditAnywhere, Category = "Rigs")
	TObjectPtr<UCameraRigAsset> LockOnRig;

	UPROPERTY(EditAnywhere, Category = "Rigs")
	FName LockOnTargetsParameterName;

protected:
	virtual FCameraDirectorEvaluatorPtr OnBuildEvaluator(FCameraDirectorEvaluatorBuilder& Builder) const override;
	virtual void OnGatherRigUsageInfo(FCameraDirectorRigUsageInfo& UsageInfo) const override;
};
