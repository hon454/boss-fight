#pragma once

#include "MVVMViewModelBase.h"
#include "UI/BFLockOnReticleRules.h"
#include "BFLockOnReticleViewModel.generated.h"

class UBFLockOnReticleSettings;
class UMaterialInstanceDynamic;
class UMaterialInterface;

namespace BFLockOnReticleMaterial
{
	extern BOSSFIGHT_API const FName CoreRatio;
	extern BOSSFIGHT_API const FName CoreEdgeSoftness;
	extern BOSSFIGHT_API const FName HaloOpacity;
	extern BOSSFIGHT_API const FName CoreColor;
	extern BOSSFIGHT_API const FName HaloColor;
}

UCLASS(BlueprintType)
class BOSSFIGHT_API UBFLockOnReticleViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void Initialize(const UBFLockOnReticleSettings* InSettings);
	// Takes the size and the look from the settings again.
	void ApplySettings();
	void Advance(float DeltaSeconds, const TOptional<FVector>& LockedPointLocation);
	void Place(const TOptional<FVector2D>& ScreenPixels, const FVector2D& ViewportPixels, float ViewportScale);

	const FVector& GetPointLocation() const { return PointLocation; }
	const FVector2D& GetScreenPosition() const { return ScreenPosition; }
	const FVector2D& GetScale() const { return Scale; }
	float GetOpacity() const { return Opacity; }
	float GetDiameter() const { return Diameter; }
	bool IsVisible() const { return bVisible; }
	UMaterialInterface* GetMaterial() const { return Material; }

private:
	// Centre of the reticle in widget units of the full screen HUD widget.
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Lock-On Reticle", meta = (AllowPrivateAccess = true))
	FVector2D ScreenPosition = FVector2D::ZeroVector;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Lock-On Reticle", meta = (AllowPrivateAccess = true))
	FVector2D Scale = FVector2D::UnitVector;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Lock-On Reticle", meta = (AllowPrivateAccess = true))
	float Opacity = 0.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Lock-On Reticle", meta = (AllowPrivateAccess = true))
	float Diameter = 0.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Lock-On Reticle", meta = (AllowPrivateAccess = true))
	bool bVisible = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Lock-On Reticle", meta = (AllowPrivateAccess = true))
	TObjectPtr<UMaterialInterface> Material;

	UPROPERTY()
	TObjectPtr<const UBFLockOnReticleSettings> Settings;

	FBFLockOnReticleState State;
	FVector PointLocation = FVector::ZeroVector;
};
