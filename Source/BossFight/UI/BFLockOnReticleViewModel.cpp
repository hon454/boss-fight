#include "UI/BFLockOnReticleViewModel.h"

#include "Materials/MaterialInstanceDynamic.h"
#include "UI/BFLockOnReticleSettings.h"

namespace BFLockOnReticleMaterial
{
	const FName CoreRatio(TEXT("Core Ratio"));
	const FName CoreEdgeSoftness(TEXT("Core Edge Softness"));
	const FName HaloOpacity(TEXT("Halo Opacity"));
	const FName CoreColor(TEXT("Core Color"));
	const FName HaloColor(TEXT("Halo Color"));
}

void UBFLockOnReticleViewModel::Initialize(const UBFLockOnReticleSettings* InSettings)
{
	Settings = InSettings;
	State = FBFLockOnReticleState();
	UE_MVVM_SET_PROPERTY_VALUE(bVisible, false);
	ApplySettings();
}

void UBFLockOnReticleViewModel::ApplySettings()
{
	if (!Settings)
	{
		return;
	}
	UE_MVVM_SET_PROPERTY_VALUE(Diameter, Settings->HaloDiameter);
	if (!Settings->Material)
	{
		return;
	}
	UMaterialInstanceDynamic* Instance = Cast<UMaterialInstanceDynamic>(Material);
	if (!Instance || Instance->Parent != Settings->Material)
	{
		Instance = UMaterialInstanceDynamic::Create(Settings->Material, this);
	}
	Instance->SetScalarParameterValue(BFLockOnReticleMaterial::CoreRatio, Settings->HaloDiameter > 0.f ? Settings->CoreDiameter / Settings->HaloDiameter : 0.f);
	Instance->SetScalarParameterValue(BFLockOnReticleMaterial::CoreEdgeSoftness, Settings->CoreEdgeSoftness);
	Instance->SetScalarParameterValue(BFLockOnReticleMaterial::HaloOpacity, Settings->HaloOpacity);
	Instance->SetVectorParameterValue(BFLockOnReticleMaterial::CoreColor, FLinearColor(Settings->CoreColor));
	Instance->SetVectorParameterValue(BFLockOnReticleMaterial::HaloColor, FLinearColor(Settings->HaloColor));
	UE_MVVM_SET_PROPERTY_VALUE(Material, Instance);
}

void UBFLockOnReticleViewModel::Advance(float DeltaSeconds, const TOptional<FVector>& LockedPointLocation)
{
	if (!Settings)
	{
		return;
	}
	if (LockedPointLocation.IsSet())
	{
		PointLocation = LockedPointLocation.GetValue();
	}
	State = BFLockOnReticleRules::Advance(State, Settings->GetTiming(), LockedPointLocation.IsSet(), DeltaSeconds);
	UE_MVVM_SET_PROPERTY_VALUE(Scale, FVector2D(State.Appearance.Scale));
	UE_MVVM_SET_PROPERTY_VALUE(Opacity, State.Appearance.Opacity);
}

void UBFLockOnReticleViewModel::Place(const TOptional<FVector2D>& ScreenPixels, const FVector2D& ViewportPixels, float ViewportScale)
{
	const bool bShown = State.Phase != EBFLockOnReticlePhase::Hidden && ViewportScale > 0.f && BFLockOnReticleRules::IsOnScreen(ScreenPixels, ViewportPixels);
	if (bShown)
	{
		UE_MVVM_SET_PROPERTY_VALUE(ScreenPosition, ScreenPixels.GetValue() / ViewportScale);
	}
	UE_MVVM_SET_PROPERTY_VALUE(bVisible, bShown);
}
