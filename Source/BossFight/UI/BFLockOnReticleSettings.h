#pragma once

#include "Engine/DataAsset.h"
#include "UI/BFLockOnReticleRules.h"
#include "BFLockOnReticleSettings.generated.h"

class UMaterialInterface;

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFLockOnReticleSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	FBFLockOnReticleTiming GetTiming() const;

	// Core diameter in pixels on a 1080 pixel high screen.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = 0.0))
	float CoreDiameter = 0.f;

	// Outer diameter of the halo, and the size of the whole reticle, in pixels on a 1080 pixel high screen.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = 0.0))
	float HaloDiameter = 0.f;

	// Width of the blend from core to halo on each side of the core edge, as a share of the core radius.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = 0.01, ClampMax = 1.0))
	float CoreEdgeSoftness = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Color")
	FColor CoreColor = FColor::White;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Color")
	FColor HaloColor = FColor::White;

	// Opacity of the halo at the core edge. It falls to 0 at the outer diameter.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Color", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float HaloOpacity = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Material")
	TObjectPtr<UMaterialInterface> Material;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Acquire", meta = (ClampMin = 0.0, Units = "s"))
	float AcquireSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Acquire", meta = (ClampMin = 0.0))
	float AcquireStartScale = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Acquire", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float AcquireStartOpacity = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Acquire", meta = (ClampMin = 1.0))
	float AcquireEaseExponent = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Release", meta = (ClampMin = 0.0, Units = "s"))
	float ReleaseSeconds = 0.f;
};
